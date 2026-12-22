#include <math.h>
#include <float.h>

#include <X11/cursorfont.h>
/* keycodes */
#include <X11/keysym.h>

#include "monitor.h"
#include "bar.h"
#include "client.h"
#include "main.h"
#include "util.h"

#include <string.h>

extern WM _wm;
extern XCBAtom netatom[];

void
arrangemon(Monitor *m)
{
    Desktop *desk;
    for(desk = m->desktops; desk; desk = nextdesktop(desk))
    {   arrange(desk);
    }
}

void
arrangemons(void)
{
    Monitor *m;
    for(m = _wm.mons; m; m = nextmonitor(m))
    {   arrangemon(m);
    }
}

/* NOT RECOMMENDED AS REQUIRES MANUAL SETTING OF DESKTOP->NUM */
void
attachdesktop(Monitor *m, Desktop *desktop)
{
    desktop->mon = m;
    desktop->num = 0;
    /* can use attach helper here */
    desktop->next = m->desktops;
    m->desktops = desktop;

    if(desktop->next)
    {   desktop->next->prev = desktop;
    }
    else
    {   m->desklast = desktop;
    }

    desktop->prev = NULL;
    m->deskcount++;
}

void
attachdesktoplast(Monitor *m, Desktop *desk)
{
    if(!m->desktops)
    {
        attachdesktop(m, desk);
        return;
    }

    desk->mon = m;
    desk->next = NULL;
    desk->prev = m->desklast;
    m->desklast->next = desk;
    m->desklast = desk;
    desk->num = m->deskcount++;
}

#define __detach_helper(NAME, TYPE, STRUCT, HEAD, NEXT, PREV, LAST)                                       \
                                                                do                                        \
                                                                {                                         \
                                                                    if(!ASSERT(STRUCT))                         \
                                                                    {   DebugWarn("Struct is NULL");            \
                                                                    }                                           \
                                                                    else if(!STRUCT->PREV && !STRUCT->NEXT && HEAD != STRUCT && LAST != STRUCT)\
                                                                    {   DebugWarn("Struct is not attached to list"); \
                                                                    }                                           \
                                                                    /* Make sure list is valid */               \
                                                                    else if(!ASSERT(                            \
                                                                        STRUCT->PREV                            \
                                                                            ?                                   \
                                                                            STRUCT->PREV->NEXT == STRUCT        \
                                                                            :                                   \
                                                                            HEAD == STRUCT                      \
                                                                    ))                                          \
                                                                    {   DebugWarn("Struct does not appear to be connected to list correctly in its previous"); \
                                                                    }                                           \
                                                                    /* Make sure list is valid */               \
                                                                    else if(!ASSERT(                            \
                                                                        STRUCT->NEXT                            \
                                                                            ?                                   \
                                                                            STRUCT->NEXT->PREV == STRUCT        \
                                                                            :                                   \
                                                                            LAST == STRUCT                      \
                                                                    ))                                          \
                                                                    {   DebugWarn("Struct does not appear to be connected to list correctly in its next");  \
                                                                    }                                           \
                                                                    else                                        \
                                                                    {                                           \
                                                                        if(STRUCT->PREV)                        \
                                                                        {   STRUCT->PREV->NEXT = STRUCT->NEXT;  \
                                                                        }                                       \
                                                                        else                                    \
                                                                        {   HEAD = STRUCT->NEXT;                \
                                                                        }                                       \
                                                                                                                \
                                                                        if(STRUCT->NEXT)                        \
                                                                        {   STRUCT->NEXT->PREV = STRUCT->PREV;  \
                                                                        }                                       \
                                                                        else                                    \
                                                                        {   LAST = STRUCT->PREV;                \
                                                                        }                                       \
                                                                                                                \
                                                                        STRUCT->NEXT = NULL;                    \
                                                                        STRUCT->PREV = NULL;                    \
                                                                    }                                           \
                                                                } while(0)


void
detachdesktop(Monitor *m, Desktop *desktop)
{
    __detach_helper(desktop, Desktop, desktop, m->desktops, next, prev, m->desklast);
    desktop->mon = NULL;

    if(ASSERT(m->deskcount > 0))
    {   --m->deskcount;
    }
    else
    {   DebugWarn("FIXME: Attempted to detach too many desktops, ignoring...");
    }
}

void
cleanupmon(Monitor *m)
{
    Desktop *desk = NULL;
    Desktop *desknext = NULL;

    desk = m->desktops;

    if(_wm.mons == m)
    {   _wm.mons = m->next;
    }
    else
    {
        Monitor *mi;
        for(mi = _wm.mons; mi && mi->next != m; mi= mi->next);

        if(mi)
        {   mi->next = m->next;
        }
    }

    while(desk)
    {
        desknext = desk->next;
        cleanupdesktop(desk);
        desk = desknext;
    }

    free(m);
    m = NULL;
}

void
cleanupmons(void)
{
    Monitor *m = NULL;
    Monitor *mnext = NULL;

    m = _wm.mons;

    while(m)
    {
        mnext = m->next;
        cleanupmon(m);
        m = mnext;
    }

    _wm.mons = NULL;
    _wm.selmon = NULL;
}

Monitor *
createmon(void)
{
    Monitor *m = calloc(1, sizeof(Monitor ));

    if(!m)
    {   /* while calling "DIE" may seem extreme frankly we cannot afford a monitor to fail alloc. */
        DIE("%s", "(OutOfMemory) Could not alloc enough memory for a Monitor");
        return NULL;
    }

    m->mx = m->my = 0;
    m->mw = m->mh = 0;
    m->wx = m->wy = 0;
    m->ww = m->wh = 0;
    m->next = NULL;
    m->deskcount = 0;
    m->desklast = NULL;
    setdesktopcount(m, 10);
    m->desksel = m->desktops;
    return m;
}

Desktop *
desktopnumtodesktop(Monitor *m, u16 num)
{
    Desktop *desk = m->desktops;

    for(; desk && desk->num != num; desk = nextdesktop(desk));

    return desk;
}

Desktop *
desktopnumindextodesktop(Monitor *m, u16 index)
{
    Desktop *desk = m->desktops;
    u16 i = 0;

    for(; desk && i != index; desk = nextdesktop(desk), ++i);

    return desk;
}

Cardinal
dirtoemptymonl(Monitor *base)
{
    if(!base)
    {   return CardinalCount;
    }

    if(moncount() == 1)
    {   return CardinalCount;
    }

    if(_wm.mons)
    {
        if(!nextmonitor(_wm.mons))
        {   return CardinalCount;
        }
    }

    enum { DX, DY, D_LAST};

    /* when meauring a triangle in gemoetry class we learned that...
     * A right triangle has a hypotenuse of length 1, and the two legs are of equal length.
     * The length of each leg is 1/sqrt(2), which is approximately 0.7071.
     * idk - chatgpt
     *
     */
    const float inv_sqrt2 = 0.7071f;

    static const double key[CardinalCount][D_LAST] =
    {
        [North]     = {  0.0,       -1.0       },
        [NorthEast] = {  inv_sqrt2, -inv_sqrt2 },
        [East]      = {  1.0,        0.0       },
        [SouthEast] = {  inv_sqrt2,  inv_sqrt2 },
        [South]     = {  0.0,        1.0       },
        [SouthWest] = { -inv_sqrt2,  inv_sqrt2 },
        [West]      = { -1.0,        0.0       },
        [NorthWest] = { -inv_sqrt2, -inv_sqrt2 },
    };

    const double bx = base->mx + base->mw / 2.0;
    const double by = base->my + base->mh / 2.0;

    double rx = 0.0;
    double ry = 0.0;

    u32 nmons = 0;

    Monitor *m;

    for(m = _wm.mons; m; m = nextmonitor(m))
    {
        if(m == base)
        {   continue;
        }

        const double mx = m->mx + m->mw / 2.0;
        const double my = m->my + m->mh / 2.0;

        double dx = mx - bx;
        double dy = my - by;

        const double len = sqrt(dx * dx + dy * dy);

        if(len <= 0.0)
        {   continue;
        }

        dx /= len;
        dy /= len;

        rx -= dx;
        ry -= dy;

        ++nmons;
    }

    if(!nmons)
    {   return CardinalCount;
    }

    Cardinal best = CardinalCount;
    Cardinal dir;

    const float MIN_PRECISION = .0000001f;

    if(fabs(rx) > MIN_PRECISION || fabs(ry) > MIN_PRECISION)
    {
        double bestscore = -DBL_MAX;

        for(dir = 0; dir < CardinalCount; ++dir)
        {
            const double score = rx * key[dir][DX] + ry * key[dir][DY];

            if(score > bestscore)
            {
                bestscore = score;
                best = dir;
            }
        }

        return best;
    }

    double bestpressure = DBL_MAX;

    for(dir = 0; dir < CardinalCount; dir++)
    {
        double pressure = 0.0;

        for(m = _wm.mons; m; m = nextmonitor(m))
        {
            if(m == base)
            {   continue;
            }

            const double mx = m->mx + m->mw / 2.0;
            const double my = m->my + m->mh / 2.0;

            double dx = mx - bx;
            double dy = my - by;

            const double len = sqrt(dx * dx + dy * dy);

            if(len <= 0.0)
            {   continue;
            }

            dx /= len;
            dy /= len;

            const double dot = dx * key[dir][DX] + dy * key[dir][DY];

            if(dot > 0.0)
            {   pressure += dot;
            }
        }

        if(pressure < bestpressure)
        {
            bestpressure = pressure;
            best = dir;
        }
    }

    return best;
}

Monitor *
dirtomon(Monitor *base, Cardinal dir)
{
    enum { DX, DY, D_LAST};

    static const i8 key[CardinalCount][D_LAST] =
    {
        [North]     = { [DX] = 0,  [DY] = -1 },
        [South]     = { [DX] = 0,  [DY] = 1  },
        [East]      = { [DX] = 1,  [DY] = 0  },
        [West]      = { [DX] = -1, [DY] = 0  },
        [NorthEast] = { [DX] = 1,  [DY] = -1 },
        [NorthWest] = { [DX] = -1, [DY] = -1 },
        [SouthEast] = { [DX] = 1,  [DY] = 1  },
        [SouthWest] = { [DX] = -1, [DY] = 1  }
    };

    Monitor *m;
    Monitor *pick = NULL;

    i32 bx = base->mx + base->mw / 2;
    i32 by = base->my + base->mh / 2;

    i64 best = INT64_MAX;

    for(m = _wm.mons; m; m = nextmonitor(m))
    {
        if(m == base)
        {   continue;
        }

        i32 mx = m->mx + m->mw / 2;
        i32 my = m->my + m->mh / 2;

        i32 rx = mx - bx;
        i32 ry = my - by;

        i32 forward = rx * key[dir][DX] + ry * key[dir][DY];

        if(forward <= 0 )
        {   continue;
        }

        i32 side = rx * key[dir][DY] - ry * key[dir][DX];

        if(labs(side) > forward)
        {   continue;
        }

        i64 score = (i64)side * side * 4 + (i64)forward * forward;

        if(score < best)
        {
            best = score;
            pick = m;
        }
    }

    return pick;
}

u32
rectmoncount(i32 x, i32 y, i32 w, i32 h)
{
    Monitor *m;
    u32 count = 0;


    /* TODO: GCC is complaining about something here */
    if(unlikely(x > INT16_MAX || y > INT16_MAX || w > UINT16_MAX || h > UINT16_MAX))
    {
        DebugError("FIXME: Overflow in rectmoncount, returning 0. x: %d, y: %d, w: %d, h: %d", x, y, w, h);
        return 0;
    }


    for(m = _wm.mons; m; m = nextmonitor(m))
    {
        if(INTERSECTMON(x, y, w, h, m) > 0)
        {   ++count;
        }
    }

    return count;
}

Monitor *
recttomon(i16 x, i16 y, u16 w, u16 h)
{
	Monitor *m, *r = NULL;
	i32 a, area = 0;

	for (m = _wm.mons; m; m = m->next)
		if ((a = INTERSECTMON(x, y, w, h, m)) > area) {
			area = a;
			r = m;
		}
	return r;
}


i32
moncount(void)
{
    Monitor *m;
    i32 count = 0;

    for(m = _wm.mons; m; m = nextmonitor(m))
    {   ++count;
    }

    return count;
}


Monitor *
nextmonitor(Monitor *m)
{
    return m ? m->next : m;
}

void
setdesktopcount(Monitor *m, uint16_t desktops)
{
    const u8 MIN_DESKTOPS = 1;

    if(desktops < MIN_DESKTOPS)
    {   Debug0("Cannot make desktop count less than possible.");
        return;
    }

    if(m->deskcount == desktops)
    {
        Debug("Desktops are already at specified capacity: [%u]", desktops);
        return;
    }

    while(m->deskcount < desktops)
    {
        Desktop *desk = createdesktop();

        if(!desk)
        {   break;
        }

        attachdesktoplast(m, desk);
    }

    while(m->deskcount > desktops)
    {
        Desktop *desk = m->desklast;

        if(!desk || !desk->prev)
        {   break;
        }

        Desktop *prev = desk->prev;

        Client *c = startclient(desk);

        while(c)
        {
            Client *next = nextclient(c);
            setclientdesktop(c, prev);
            c = next;
        }

        if(m->desksel == desk)
        {   m->desksel = prev;
        }

        detachdesktop(m, desk);
        cleanupdesktop(desk);
    }



    /* this does 2 things.
     * 1. Prevents a crash if m is made in createmon() and has no intialized _wm.selmon
     * 2. Only updates changes when we are on a different mon
     */
    if(_wm.selmon && _wm.selmon == m)
    {
        updatedesktopnames();
        updatedesktopnum();
        updatedesktopviewport();
        updatedesktopworkarea();
    }
}

void
setdesktopsel(Monitor *mon, Desktop *desksel)
{
    if(desksel->mon != mon)
    {
        /* TODO maybe add functionality to detach desktop or something? */
        Debug0("Cant set desktop of different monitor, FIXME");
        return;
    }

    if(mon->desksel != desksel)
    {
        Desktop *prevdesk = mon->desksel;
        Desktop *desk;
        Client *c;

        mon->desksel = desksel;

        for(desk = mon->desktops; desk; desk = nextdesktop(desk))
        {
            if(desk == desksel)
            {   continue;
            }

            c = laststack(desk);

            while(c)
            {
                Client *prev = prevstack(c);

                if(ISSTICKY(c))
                {   setclientdesktop(c, desksel);
                }

                c = prev;
            }
        }

        arrangeqc(desksel);

        /* show currrent desktop */
        for(c = laststack(desksel); c; c = prevstack(c))
        {   showhide(c);
        }

        /* hide previous dekstops */
        for(c = laststack(prevdesk); c; c = prevstack(c))
        {   showhide(c);
        }

        updatedesktop();
    }
    else
    {   Debug0("Same desktop, no change.");
    }
}

void
setdesktopseli(Monitor *mon, uint16_t num)
{
    Desktop *desk = mon->desktops;

    for(; desk && desk->num != num; desk = nextdesktop(desk));

    if(desk)
    {   setdesktopsel(mon, desk);
    }
    else
    {   Debug0("Desktop was not in range defaulting to no desktop change.");
    }
}

void
setmonsel(Monitor *m)
{
    if(!m || _wm.selmon == m)
    {   return;
    }

    Monitor *old = _wm.selmon;

    if(old && old->desksel->sel)
    {   unfocus(old->desksel->sel, 1);
    }

    _wm.selmon = m;

    if(old && old->desksel)
    {   arrangeqc(old->desksel);
    }

    if(m && m->desksel)
    {   arrangeqc(m->desksel);
    }

    updatedesktopnum();
    updatedesktopnames();
    updatedesktopviewport();
    updatedesktopworkarea();
    updatedesktop();

    /* Debug0("Changed Monitor."); */
}

#ifdef XINERAMA
static int
isuniquegeom(XCBXineramaScreenInfo *unique, size_t n, XCBXineramaScreenInfo *info)
{
    while(n--)
    {   if(unique[n].x_org == info->x_org && unique[n].y_org == info->y_org && unique[n].width == info->width && unique[n].height == info->height)
        {   return 0;
        }
    }
    return 1;
}
#endif
int
updategeom(void)
{
	int dirty = 0;

#ifdef XINERAMA
    int xienabled = 0;
    int xiactive = 0;
    XCBQueryExtension *extrep = NULL;
    XCBXineramaIsActive *xia = NULL;

    /* check if we even have the extension enabled */
    extrep = (XCBQueryExtension *)xcb_get_extension_data(_wm.dpy, &xcb_xinerama_id);
    xienabled = (extrep && extrep->present);

    if(xienabled)
    {
        xcb_xinerama_is_active_cookie_t xcookie = xcb_xinerama_is_active(_wm.dpy);
        /* let event handler handle a Xinerama error */
        xia = xcb_xinerama_is_active_reply(_wm.dpy, xcookie, NULL);
        xiactive = xia && xia->state;

        free(xia);
    }
    /* assume no error and proceed */
    if(xiactive)
    {
        int i, j, n, nn;
        Monitor *m = NULL;
        XCBGenericError *err = NULL;
        XCBXineramaQueryScreens *xsq = NULL;
        XCBXineramaScreenInfo *info = NULL, *unique = NULL;

        xsq = xcb_xinerama_query_screens_reply(_wm.dpy, xcb_xinerama_query_screens_unchecked(_wm.dpy), &err);
        if(!xsq || err)
        {
            /* were fucked */
            DIECAT("%s", "Xinerama is broken, contact a developer to fix this issue");
        }


        info = xcb_xinerama_query_screens_screen_info(xsq);
        nn = xcb_xinerama_query_screens_screen_info_length(xsq);


        for(n = 0, m = _wm.mons; m; m = m->next, ++n);
		/* only consider unique geometries as separate screens */
        unique = calloc(nn, sizeof(XCBXineramaScreenInfo));
        if(!unique)
        {   return dirty;
        }
        for(i = 0, j = 0; i < nn; ++i)
        {   if(isuniquegeom(unique, j, &info[i]))
            {   memcpy(&unique[j++], &info[i], sizeof(xcb_xinerama_screen_info_t));
            }
        }

        free(xsq);
        nn = j;

		/* new monitors if nn > n */
		for (i = n; i < nn; ++i)
        {
			for (m = _wm.mons; m && m->next; m = m->next);
			if (m)
            {   m->next = createmon();
            }
			else
            {   _wm.mons = createmon();
            }
		}
		for (i = 0, m = _wm.mons; i < nn && m; m = m->next, ++i)
			if (i >= n
			|| unique[i].x_org != m->mx || unique[i].y_org != m->my
			|| unique[i].width != m->mw || unique[i].height != m->mh)
			{
				dirty = 1;
				m->mx = m->wx = unique[i].x_org;
				m->my = m->wy = unique[i].y_org;
				m->mw = m->ww = unique[i].width;
				m->mh = m->wh = unique[i].height;
                /* we should update the bar position if we have one */
                //updatebarpos(m);
                //ASSERT(0);
			}
		/* removed monitors if n > nn */
		for (i = nn; i < n; ++i)
        {
            /* get last mon */
			for (m = _wm.mons; m && m->next; m = m->next)
            /* this semi colon just silences clang errors, no other reasons its there
             * yes its for the loop above
             */
                ;

            /* clang gets angry here for some reason (which is why we need the assert) */
            if(ASSERT(m))
            {
                Desktop *desk;

                for(desk = m->desktops; desk; desk = desk->next)
                {
                    Client *c1;

                    /* move all clients in NOW deleted monitor to the first monitor desktop */
                    for(c1 = startclient(desk); c1;)
                    {
                        dirty = 1;

                        Client *next = nextclient(c1);
                        setclientdesktop(c1, _wm.mons->desktops);
                        c1 = next;
                    }
                }

			    if (m == _wm.selmon)
                {   _wm.selmon = _wm.mons;
                }
			    cleanupmon(m);
            }
		}
		free(unique);
	} else
#endif /* XINERAMA */
	{  /* default monitor setup */
		if (!_wm.mons)
        {   _wm.mons = createmon();
        }
		if (_wm.mons->mw != _wm.sw || _wm.mons->mh != _wm.sh)
        {
			dirty = 1;
			_wm.mons->mw = _wm.mons->ww = _wm.sw;
			_wm.mons->mh = _wm.mons->wh = _wm.sh;
            /* we should update the bar position if we have one */
            //updatebarpos(_wm.mons);
            //ASSERT(0);
		}
	}

	if (dirty)
    {
		_wm.selmon = wintomon(_wm.root);
        _wm.selmon = _wm.selmon ? _wm.selmon : _wm.mons;
	}

	return dirty;
}

void
updateclientlist(XCBWindow win, enum ClientListModes type)
{
    switch(type)
    {
        case ClientListAdd:
            /* This allows for restart() to keep windows mapped on exit, basically it reduces flicker greatly. */
            XCBAddToSaveSet(_wm.dpy, win);
            break;
        case ClientListRemove:
            /* Destroyed windows are auto removed from saveset */
            if(wintoclient(win))
            {   XCBRemoveFromSaveSet(_wm.dpy, win);
            }
            break;
        case ClientListReload:
            break;
        default:
            (void)ASSERT(0);
            return;
    }

    /* Debug("%d", GArrayEnd(&_wm.clients)); */

    garray_i it;

    for(it = GArrayStart(&_wm.clients); it < GArrayEnd(&_wm.clients); ++it)
    {
        /* we dont need to find anythig in reload */
        if(type == ClientListReload || type == ClientListAdd)
        {   break;
        }

        XCBWindow *winsearch = GArrayAt(&_wm.clients, it);
        int status;

        if(!ASSERT(winsearch))
        {
            DebugWarn("Failed to get window");
            continue;
        }

        if(*winsearch == win)
        {
            status = GArrayDelete(&_wm.clients, it);

            /* if we failed for some reason just replace it with nothing */
            if(status == EXIT_FAILURE)
            {   GArrayReplace(&_wm.clients, NULL, it);
            }

            break;
        }
    }

    if(type == ClientListAdd)
    {   GArrayPushBack(&_wm.clients, &win);
    }

    void *data = NULL;
    size_t item_len = 0;
    size_t item_size = 0;
    XCBWindow nowins = XCB_NONE;

    GArrayGetArray(&_wm.clients, &data, &item_len, NULL, &item_size);

    if(!data)
    {
        data = &nowins;
        item_size = sizeof(XCBWindow);
        item_len = 0;
    }

    if(!ASSERT(item_size == sizeof(XCBWindow)))
    {
        DebugError("item size is incorrect size.");
        return;
    }

    /* DEBUGGING */
    /*
    for(garray_i i = GArrayStart(&_wm.clients); i < GArrayEnd(&_wm.clients); ++i)
    {   Debug("%d", *(XCBWindow *)GArrayAt(&_wm.clients, i));
    }
    */

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetClientList],
            XCB_ATOM_WINDOW, 32, XCBPropModeReplace, (const char *)data, item_len);
}

/* TODO: global stacking order between desktops and monitors may be wrong but local monitor shouold be right */
void
updateclientstackinglist(void)
{
    Monitor *m;
    Desktop *desk;
    Client *c;
    int status;


    status = GArrayMoveHead(&_wm.clientstacking, GArrayStart(&_wm.clientstacking));

    if(!ASSERT(status == EXIT_SUCCESS))
    {   return;
    }

    /* Desktops are lowered like this in restackc make sure that DEsktop clients are below every other client */
    for(m = _wm.mons; m; m = nextmonitor(m))
    {
        for(desk = m->desktops; desk; desk = nextdesktop(desk))
        {
            for(c = startstack(desk); c; c = nextstack(c))
            {
                if(ISDESKTOP(c))
                {   GArrayInsert(&_wm.clientstacking, &c->win, GArrayStart(&_wm.clientstacking));
                }
            }
        }
    }

    for(m = _wm.mons; m; m = m->next)
    {
        for(desk = m->desklast; desk; desk = prevdesktop(desk))
        {
            if(desk == m->desksel)
            {   continue;
            }

            for(c = laststack(desk); c; c = prevstack(c))
            {
                if(ISDESKTOP(c))
                {   continue;
                }

                status = GArrayPushBack(&_wm.clientstacking, &c->win);

                /* stacking isnt that important to care about failign to pushback some clients */
                if(!likely(status == EXIT_SUCCESS))
                {   DebugWarn("Failed to push client for whatever reason: [%d]", c->win);
                }
            }
        }

        desk = m->desksel;

        for(c = laststack(desk); c; c = prevstack(c))
        {
            if(ISDESKTOP(c))
            {   continue;
            }

            status = GArrayPushBack(&_wm.clientstacking, &c->win);

            /* stacking isnt that important to care about failign to pushback some clients */
            if(!likely(status == EXIT_SUCCESS))
            {   DebugWarn("Failed to push client for whatever reason: [%d]", c->win);
            }
        }
    }

    void *data = NULL;
    size_t item_len = 0;
    size_t item_size = 0;
    XCBWindow nowins = XCB_NONE;

    GArrayGetArray(&_wm.clientstacking, &data, &item_len, NULL, &item_size);

    if(!data)
    {
        data = &nowins;
        item_size = sizeof(XCBWindow);
        item_len = 0;
    }

    if(!ASSERT(item_size == sizeof(XCBWindow)))
    {
        Debug0("item size is incorrect size.");
        return;
    }

    /* DEBUGGING */
    /*
    for(garray_i i = GArrayStart(&_wm.clients); i < GArrayEnd(&_wm.clients); ++i)
    {   Debug("%d", *(XCBWindow *)GArrayAt(&_wm.clients, i));
    }
    */

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetClientListStacking],
            XCB_ATOM_WINDOW, 32, XCBPropModeReplace, (const char *)data, item_len);
}

/* this function is really slow, slower than malloc use only in startup or rare mapping changes */
void
updatenumlockmask(void)
{
    XCBKeyboardModifier *reply;
    XCBGenericError *err = NULL;

    reply = xcb_get_modifier_mapping_reply(_wm.dpy, xcb_get_modifier_mapping(_wm.dpy), &err);

    if(err)
    {
        if(reply)
        {   free(reply);
        }

        free(err);
        return;
    }

    if(!reply)
    {   return;
    }

	xcb_keycode_t *codes = xcb_get_modifier_mapping_keycodes(reply);
    xcb_keycode_t *numlock_codes = xcb_key_symbols_get_keycode(_wm.syms, XK_Num_Lock);

    _wm.numlockmask = 0;

    if(numlock_codes)
    {

        unsigned int i, j;

        for(i = 0; i < 8; ++i)
        {
            for(j = 0; j < reply->keycodes_per_modifier; ++j)
            {
                xcb_keycode_t *code;

                for(code = numlock_codes; *code != XCB_NO_SYMBOL; ++code)
                {
                    if(codes[i * reply->keycodes_per_modifier + j] == *code)
                    {
                        _wm.numlockmask = (1 << i);
                        break;
                    }
                }
            }
        }

        free(numlock_codes);
    }

    free(reply);
}

Monitor *
wintomon(XCBWindow win)
{
    i16 x, y;
    Client *c;

    if(win == _wm.root && getrootptr(&x, &y))
    {
        Monitor *m = recttomon(x, y, 1, 1);

        if(m)
        {   return m;
        }
    }

    if ((c = wintoclient(win)))
    {   return c->desktop->mon;
    }

    return NULL;
}
