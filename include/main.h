#ifndef __WM__H__
#define __WM__H__

#include <stdio.h>
#include <signal.h>

#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>

#include "settings.h"
#include "client.h"
#include "desktop.h"
#include "monitor.h"
#include "prop.h"
#include "getprop.h"
#include "x.h"
#include "safebool.h"
#include "util.h"
#include "GArray/garray.h"
#include "Shapes/shapes.h"
#include "legacy/floating.h"
#include "stacking.h"

#ifndef MARK
#define MARK    "Generic X Server Event Handler (XEH)"
#endif

#define __CLIENTS__ __CLIENTS__

/* CONSTANTS */
#define INTERSECT(x,y,w,h,m)    (MAX(0, MIN((x)+(w),(m)->wx+(m)->ww) - MAX((x),(m)->wx)) \
                                * MAX(0, MIN((y)+(h),(m)->wy+(m)->wh) - MAX((y),(m)->wy)))
#define INTERSECTMON(x,y,w,h,m) ((i64)MAX(0, MIN((x)+(w), (m)->mx+(m)->mw) \
                                - MAX((x), (m)->mx)) \
                                * MAX(0, MIN((y)+(h), (m)->my+(m)->mh) \
                                - MAX((y), (m)->my)))

#define SESSION_FILE            "/tmp/vox-session"
#define BORKED                  "NOT_SET"

enum { BUTTONMASK = (XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_BUTTON_RELEASE) };
enum { MOUSEMASK = (BUTTONMASK | XCB_EVENT_MASK_POINTER_MOTION) };



/* Modern X implementations allof some ~2000 clients
 * But this would still only be roughly 10 xcb_change_property, \
 * which is still nothing compared to previous implementaitons,
 * Yes xcb_change_property is slow, very slow.
 */
enum
X11DefaultsWM
{
    X11_DEFAULT_MAX_WINDOW_LIMIT = 256,
};

enum
RestartType
{
    NoRestart,
    SoftRestart,
    HardRestart
};

typedef union  Arg Arg;
typedef struct WM WM;
typedef struct MotifWmHints MotifWmHints;
typedef struct WMWork WMWork;

union
Arg
{
    int32_t i;              /* i  -> int            */
    uint32_t ui;            /* ui -> unsigned int   */
    int64_t l;              /* l  -> long int       */
    uint64_t ul;            /* ul -> unsigned long  */
    float f;                /* f  -> float          */
    double d;               /* d  -> double         */
    void *v;                /* v  -> void pointer   */
};

struct
WMWork
{
    int (*function)(XCBEvent *event, Arg arg);
    Arg arg;
    bool allocated;
};

struct
WM
{
    volatile sig_atomic_t running;  /* Running flag         */
    int numlockmask;                /* numlockmask          */
    int screen;                     /* Screen id            */

    uint16_t sw;                    /* Screen Height u16    */
    uint16_t sh;                    /* Screen Width  u16    */

    XCBWindow root;                 /* The root window      */
    XCBWindow wmcheckwin;           /* window manager check */

    XCBTimestamp lastservertime;    /* Last server time     */

    XCBDisplay *dpy;                /* The current display  */
    Monitor *selmon;                /* Selected Monitor     */
    Monitor *mons;                  /* Monitors             */
    Client *rstack;                 /* Global Stack Order   */
    Client *rlast;                  /* Last Global Stck Ordr*/
    Client *gfocus;                 /* Global focus stck ord*/
    Client *gflast;                 /* Last global focus ord*/

    size_t stackcount;              /* Global focus stack   */

    XCBKeySymbols *syms;            /* keysym alloc         */
    char *wmname;                   /* WM_NAME              */

    pthread_mutex_t mutex;          /* Mutex for main thread*/

    uint8_t flags;                  /* WM Flags,            */
    uint8_t has_error;              /* Error flag           */
    uint8_t use_threads;            /* Use thread Flag      */
    uint8_t use_watcher;            /* Watchers Flag        */
    uint8_t manual_exit;            /* Manual terminate flag*/
    uint8_t restart;                /* Restart Flag         */
    uint8_t pad[2];

    GArray clients;                 /* _NET_CLIENT_LIST     */
    GArray clientstacking;          /* above, but _STACKING */
    GArray work;                    /* WM work handle       */
};

struct
MotifWmHints
{
    /* These correspond to XmRInt resources. (VendorSE.c) */
    uint32_t flags;
    uint32_t functions;
    uint32_t decorations;
    uint32_t input_mode;
    uint32_t status;
};

/* Inital startup check if there is another window manager running.
*/
void checkotherwm(void);
/* Take over the window management. */
void checkotherwmtakeover(void);
/* Cleanups and frees any data previously allocated.
*/
void cleanup(void);
/* Cleans up the cursors. */
void cleanupcursors(void);
/* Jumps to the specified function handler for the provided event. */
void NonNull eventhandler(XCBEvent *ev);
/* Poll callback for eventhandler */
void eventhandlercallback(int fd, int events, Generic arg);

#ifdef __GLIBC__
    /* handles atexit. */
    void glibc_exithandler(int status, void *arg);
#else
    /* handles atexit. */
    /* handles atexit. */
    void exithandler(void);
#endif
/* Gets the root ptr location if possible, */
int8_t NonNullAll getrootptr(int16_t *x, int16_t *y);
/* Sends a event to the main event loop to stop running.
 */
void quit(void);
/* Attempts to restore session from SESSION_FILE for all monitors */
void restoresession(void);
/* Attempts to restore session from buff for a client */
Client *restoreclientsession(Desktop *desk, char *buff, uint16_t len);
/* Attempts to restore session from buff for a desktop */
Desktop *restoredesktopsession(Monitor *m, char *buff, uint16_t len);
/* Attempts to restore session from buff for given monitor */
Monitor *restoremonsession(char *buff, uint16_t len);
/* Attemps to restore sesion stack/focus/client variables
 * RETURN: 1 on Success.
 * RETURN: 0 on Failure.
 */
int restorestacksession(Desktop *desk, char *buff, uint16_t len);
/* Searches through every monitor for a possible big enough size to fit rectangle parametors specified */
Monitor *recttomon(int16_t x, int16_t y, uint16_t width, uint16_t height);
/* Flags RESTART, and restarts using self hosting.
 */
void restart(void);
/* Flags RESTART and sets running to 0;
 * results in execvp(self) and "restarts"
 */
void restarthard(void);
/* Main event loop */
void run(void);
/* Attemps to save session in for every monitor */
void savesession(void);
/* Attemps to save session for specified client.
 */
void saveclientsession(FILE *fw, Client *c);
/* Attemps to save session for specified desktop */
void savedesktopsession(FILE *fw, Desktop *desktop);
/* Attemps to save session from file for specified Monitor
 */
void savemonsession(FILE *fw, Monitor *m);
/* Scans for new clients on startup */
void scan(void);
/* Sets up Variables, Checks, WM specific data, etc.. */
void setup(void);
/* Sets up Atoms ID's from the XServer */
void setupatoms(void);
/* Loads CFG data into Settings struct. */
void setupcfg(void);
void setupcursors(void);
/* Sets up System related data */
void setupsys(void);
/* Setup file watchers for the wm */
void setupwatchers(void);
/* Loads WM with valid memory data */
void setupwm(void);
/* waits for childs (zombies) to die */
void sigchld(int signo);
/* Handles Signals and how we use them */
void sighandler(void);
/* Calls restart */
void sighup(int signo);
/* Calls quit */
void sigterm(int signo);
/* Error checks, and checks for certain conditions to be meet for different behaviour
 * NOTE: This is only checked when the program is about to exit.
 */
void specialconds(int argc, char *argcv[]);
/* Vital checks and data setup before any other action is performed. */
void startup(void);
/* Starts the wm basic process */
void startupwm(void);
/* Wakups the current X connection by sending a event to it */
void NonNull wakeupconnection(XCBDisplay *display, int screen);
/* Wakeup handler used for watchdog */
void watchdogwakeuphandler(void);

/* Gets the mutex availability and whether or not using LOCK_WM will do anythign.
 * This is mostly to check if we are running in SINGLE thread or MULTI-THREAD.
 *
 * RETURN: 1 on if can lock window manager.
 * RETURN: 0 on if cannot lock window manager.
 */
uint32_t CAN_LOCK_WM(void);
/* Returns pthread return values */
int LOCK_WM(void);
/* Returns pthread return values */
int TRY_LOCK_WM(void);
/* Returns pthread return values */
int UNLOCK_WM(void);
/* Determines whether or not a specified window, is related to the window manager in a important way. */
uint32_t IS_WM_WINDOW(XCBWindow win);
XCBWindow GET_WM_SN_WINDOW(void);
/* Add work that runs after events, work should not block or hang or infinite loop.
 *
 * RETURN: EXIT_SUCCESS on Success.
 * RETURN: EXIT_FAILURE on Failure.
 */
int WM_ADD_WORK(int (*func)(XCBEvent *event, Arg arg), Arg arg, bool free_on_end);

uint32_t CLEANMASK(uint32_t mask);
uint8_t __DEPRECATED__ CLEANBUTTONMASK(uint8_t MASK);

#endif
