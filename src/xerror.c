#include <stdlib.h>


#include "main.h"
#include "khash.h"

#include "xerror.h"

/* 120s default */
static const u64 TTL_MILLISECONDS = 120 * 1000;

enum { MAX_SKIP_IDS = 256 };

/* KHASH_MAP_INIT_INT does not sparse keys for some reason? Which makes performance abysmal for X resource ID's */
KHASH_INIT(__KHASH__SKIP_IDS__, khint32_t, u64, 1, kh_int_hash_func2, kh_int_hash_equal)

static khash_t(__KHASH__SKIP_IDS__) *_hashed_skip_ids = NULL;
static int initialized = 0;
static pthread_mutex_t xerror_mutex;

static int
LOCK_XERROR(void)
{
    if(initialized)
    {   return pthread_mutex_lock(&xerror_mutex);
    }

    return 0;
}

static int
UNLOCK_XERROR(void)
{
    if(initialized)
    {
        return pthread_mutex_unlock(&xerror_mutex);
    }

    return 0;
}

static bool
GET_TIME_MS(u64 *now)
{
    struct timespec ts;

    if(clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    {   return false;
    }

    *now = (u64)ts.tv_sec * 1000 + (u64)ts.tv_nsec / 1000000;

    return true;
}

static void
PURGE_EXPIRED_SKIP_IDS(u64 now)
{
    if(!initialized)
    {   return;
    }

    khint_t k;

    for(k = kh_begin(_hashed_skip_ids); k != kh_end(_hashed_skip_ids); ++k)
    {
        if(kh_exist(_hashed_skip_ids, k) && now >= kh_value(_hashed_skip_ids, k))
        {   kh_del(__KHASH__SKIP_IDS__, _hashed_skip_ids, k);
        }
    }

}

static bool
IN_SKIP_IDS(XCBWindow resource)
{
    if(!initialized || resource == XCBNone)
    {   return false;
    }

    bool ret = false;

    LOCK_XERROR();

    khint_t k = kh_get(__KHASH__SKIP_IDS__, _hashed_skip_ids, resource);

    if(k == kh_end(_hashed_skip_ids))
    {   goto UNLOCK;
    }

    u64 now;

    if(GET_TIME_MS(&now) && now >= kh_value(_hashed_skip_ids, k))
    {
        kh_del(__KHASH__SKIP_IDS__, _hashed_skip_ids, k);
        goto UNLOCK;
    }

    ret = true;

UNLOCK:
    UNLOCK_XERROR();
    return ret;
}

void
INIT_XERROR(void)
{
    if(initialized)
    {   return;
    }

    XCBSetErrorHandler(xerror);

    _hashed_skip_ids = kh_init(__KHASH__SKIP_IDS__);

    if(!_hashed_skip_ids)
    {
        DebugWarn("Failed to initialize hashed skip IDs");
        return;
    }

    int status;

    status = pthread_mutex_init(&xerror_mutex, NULL);

    if(status)
    {
        DebugWarn("Failed to initialize XERROR mutex");

        kh_destroy(__KHASH__SKIP_IDS__, _hashed_skip_ids);
        _hashed_skip_ids = NULL;

        return;
    }

    initialized = true;
}

void
DESTROY_XERROR(void)
{
    if(!initialized)
    {   return;
    }

    kh_destroy(__KHASH__SKIP_IDS__, _hashed_skip_ids);

    _hashed_skip_ids = NULL;

    pthread_mutex_destroy(&xerror_mutex);

    initialized = false;
}

void
XERROR_ADD_SKIP_ID(XCBWindow id)
{
    if(!initialized || id == XCBNone)
    {   return;
    }

    LOCK_XERROR();

    u64 now;

    if(!GET_TIME_MS(&now))
    {
        DebugWarn("Failed to get MONOTONIC time for skip ID's ignoring...");
        goto UNLOCK;
    }

    u64 expiration = now + TTL_MILLISECONDS;

    khint_t k = kh_get(__KHASH__SKIP_IDS__, _hashed_skip_ids, id);

    if(k != kh_end(_hashed_skip_ids))
    {
        kh_value(_hashed_skip_ids, k) = expiration;
        goto UNLOCK;
    }

    if(kh_size(_hashed_skip_ids) >= MAX_SKIP_IDS)
    {
        PURGE_EXPIRED_SKIP_IDS(now);

        if(kh_size(_hashed_skip_ids) >= MAX_SKIP_IDS)
        {
            DebugWarn("Skip ID array is full");
            goto UNLOCK;
        }
    }

    int err;

    k = kh_put(__KHASH__SKIP_IDS__, _hashed_skip_ids, id, &err);

    if(err < 0)
    {
        DebugWarn("Failed to add skip ID to hash table");
        goto UNLOCK;
    }

    kh_value(_hashed_skip_ids, k) = expiration;

UNLOCK:
    UNLOCK_XERROR();
}

void
xerror(XCBDisplay *display, XCBGenericError *err)
{
    if(likely(err))
    {
        if(IN_SKIP_IDS(err->resource_id))
        {   return;
        }

        char *major_code = XCBGetErrorMajorCodeText(err->major_code);
        char *minor_code = XCBGetErrorMinorCodeText(err->minor_code);
        char *error_code = XCBGetFullErrorText(err->error_code);
        DebugError(
                "%s "
                "%s "
                "%s, "
                "(%d|%d)\n",
                major_code ? major_code : "NULL",
                minor_code ? minor_code : "NULL",
                error_code ? error_code : "NULL",
                err->major_code, err->error_code
                );
#if NDEBUG
        DebugError("error_code: [%d], major_code: [%d], minor_code: [%d]\n"
              "sequence: [%d], response_type: [%d], resource_id: [%d]\n"
              "full_sequence: [%d]\n"
              ,
           err->error_code, err->major_code, err->minor_code,
           err->sequence, err->response_type, err->resource_id,
           err->full_sequence);
        XCBCookie id;
        id.sequence = err->sequence;
        (void)id;
#else
        XCBDefaultHandlerMsg(display, err);
#endif
    }
}
