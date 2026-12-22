#include <string.h>
#include <xcb/xproto.h>

#include "XCB-TRL/xcb_trl.h"
#include "client.h"
#include "decorations.h"
#include "monitor.h"
#include "desktop.h"
#include "bar.h"
#include "main.h"
#include "floating.h"
#include "util.h"

extern WM _wm;
extern UserSettings _cfg;
extern XCBAtom netatom[];

static void detachfocus(Client *c);

void
arrangeq(Desktop *desk)
{
    reorder(desk);
    restackc(desk, 0);
}

void
arrangeqc(Desktop *desk)
{
    reorder(desk);
    restackc(desk, 1);
}

void __HOT__
arrange(Desktop *desk)
{
    updatebars(desk);

    reorder(desk);
    arrangedesktop(desk);
    restackc(desk, 0);
}

void
arrangedesktop(Desktop *desk)
{
    if(unlikely(desk->layout >= LENGTH(layouts)))
    {   return;
    }

    if(layouts[desk->layout].arrange)
    {   layouts[desk->layout].arrange(desk);
    }
}


/* Macro helper */
#define __attach_helper(STRUCT, HEAD, NEXT, PREV, LAST)     do                                      \
                                                            {                                       \
                                                                STRUCT->NEXT = STRUCT->HEAD;        \
                                                                STRUCT->HEAD = STRUCT;              \
                                                                if(STRUCT->NEXT)                    \
                                                                {   STRUCT->NEXT->PREV = STRUCT;    \
                                                                }                                   \
                                                                else                                \
                                                                {   STRUCT->LAST = STRUCT;          \
                                                                }                                   \
                                                                /* prevent circular linked list */  \
                                                                STRUCT->PREV = NULL;                \
                                                            } while(0)

#define __attach_after(START, AFTER, NEXT, PREV, HEAD, LAST)        do                                  \
                                                                    {                                   \
                                                                        AFTER->NEXT = START->NEXT;      \
                                                                        AFTER->PREV = START;            \
                                                                        if(!START->NEXT)                \
                                                                        {   LAST = AFTER;               \
                                                                        }                               \
                                                                        else                            \
                                                                        {   START->NEXT->PREV = AFTER;  \
                                                                        }                               \
                                                                        START->NEXT = AFTER;            \
                                                                    } while(0)
#define __attach_before(START, BEFORE, NEXT, PREV, HEAD, LAST, ATTACH)  do                                  \
                                                                        {                                   \
                                                                            if(!START->PREV)                \
                                                                            {   ATTACH(BEFORE);             \
                                                                            }                               \
                                                                            else                            \
                                                                            {                               \
                                                                                BEFORE->PREV = START->PREV; \
                                                                                BEFORE->NEXT = START;       \
                                                                                START->PREV->NEXT = BEFORE; \
                                                                                START->PREV = BEFORE;       \
                                                                            }                               \
                                                                        } while(0)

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
attach(Client *c)
{
    if(ISOVERRIDEREDIRECT(c))
    {   return;
    }
    __attach_helper(c, desktop->clients, next, prev, desktop->clast);
}

void
attachstack(Client *c)
{
    if(ISOVERRIDEREDIRECT(c))
    {   return;
    }
    __attach_helper(c, desktop->stack, snext, sprev, desktop->slast);
}

void
attachrestack(Client *c)
{
    if(ISOVERRIDEREDIRECT(c))
    {   return;
    }
    __attach_helper(c, desktop->rstack, rnext, rprev, desktop->rlast);
}

void
attachfocus(Client *c)
{
    if(ISOVERRIDEREDIRECT(c))
    {   return;
    }
    __attach_helper(c, desktop->focus, fnext, fprev, desktop->flast);
}

void
attachfocusafter(Client *start, Client *after)
{
    if(unlikely(start == after || start->desktop != after->desktop))
    {   return;
    }

    if(ISOVERRIDEREDIRECT(after))
    {   return;
    }

    Desktop *desk = start->desktop;
    Client *sel = desk->sel;

    detachfocus(after);
    __attach_after(start, after, fnext, fprev, desk->focus, desk->flast);

    desk->sel = sel;
}

void
attachfocusbefore(Client *start, Client *after)
{
    if(unlikely(start == after || start->desktop != after->desktop))
    {   return;
    }

    if(ISOVERRIDEREDIRECT(after))
    {   return;
    }

    Desktop *desk = start->desktop;
    Client *sel = desk->sel;

    detachfocus(after);
    __attach_before(start, after, fnext, fprev, desk->focus, desk->flast, attachfocus);

    desk->sel = sel;
}

void
detach(Client *c)
{
    __detach_helper(client, Client, c, c->desktop->clients, next, prev, c->desktop->clast);
}

void
detachcompletely(Client *c)
{
    /* no ASSERT since this might happen and its a no op otherwise (dont want aborting on random debug builds) */
    if(!c->desktop)
    {
        DebugWarn("FIXME: Client has no desktop");
        return;
    }

    detach(c);
    detachfocus(c);
    detachstack(c);
    detachrestack(c);
}

void
detachstack(Client *c)
{
    __detach_helper(stack, Client, c, c->desktop->stack, snext, sprev, c->desktop->slast);
}

void
detachrestack(Client *c)
{
    __detach_helper(rstack, Client, c, c->desktop->rstack, rnext, rprev, c->desktop->rlast);
}

void
detachfocus(Client *c)
{
    __detach_helper(focus, Client, c, c->desktop->focus, fnext, fprev, c->desktop->flast);

    Desktop *desk = c->desktop;

    if (c == desk->sel)
    {   desk->sel = NULL;
    }
}

void
cleanupdesktop(Desktop *desk)
{
    Client *c = NULL;
    Client *next = NULL;

    c = startclient(desk);

    while(c)
    {
        next = nextclient(c);
        cleanupclient(c);
        c = next;
    }
    free(desk);
    desk = NULL;
}

Desktop *
createdesktop(void)
{
    Desktop *desk = calloc(1, sizeof(Desktop));
    if(!desk)
    {
        DebugWarn("FAILED TO CREATE DESKTOP");
        return NULL;
    }
    desk->layout = 0;
    desk->olayout= 0;
    desk->clients= NULL;
    desk->clast = NULL;
    desk->stack = NULL;
    desk->slast = NULL;
    desk->mon = NULL;
    return desk;
}

void
floating(Desktop *desk)
{
    /* for now just check in restack for it */
    monocle(desk);
}

void
grid(Desktop *desk)
{
    const float bgwr = USGetSetting(&_cfg, GapRatio).dataf[0];

    i32 n, cols, rows, cn, rn, i, cx, cy, cw, ch;
    i32 nx, ny;
    i32 nw, nh;
	Client *c;
    Monitor *m = desk->mon;

	for(n = 0, c = nexttiled(startstack(desk)); c; c = nexttiled(nextstack(c)), n++);
	if(n == 0)
    {   return;
    }

	/* grid dimensions */
	for(cols = 0; cols <= n/2; cols++)
    {
        if(cols*cols >= n)
        {    break;
        }
    }
    /* set layout against the general calculation: not 1:2:2, but 2:3 */
	if(n == 5)
    {   cols = 2;
    }
	rows = n / cols;

	/* window geometries */
    cw = m->ww / (cols + !cols);
    /* current column number */
	cn = 0;
    /* current row number */
	rn = 0;
	for(i = 0, c = nexttiled(startstack(desk)); c; i++, c = nexttiled(nextstack(c)))
    {
		if((i / rows) + 1 > cols - (n % cols))
        {   rows = n/cols + 1;
        }
        ch = m->wh / (rows + !rows);
		cx = m->wx + cn * cw;
		cy = m->wy + rn * ch;

        nx = cx;
        ny = cy;
        nw = cw - (WIDTH(c) - c->w);
        nh = ch - (HEIGHT(c) - c->h);

        nx += (nw - (nw * bgwr)) / 2;
        ny += (nh - (nh * bgwr)) / 2;
        nw *= bgwr;
        nh *= bgwr;

		resize(c, nx, ny, nw, nh, 0);
        ++rn;
		if(rn >= rows)
        {
			rn = 0;
            ++cn;
		}
	}
}

void
monocle(Desktop *desk)
{
    Client *c;
    Monitor *m = desk->mon;
    i32 nw, nh;
    const i32 nx = m->wx;
    const i32 ny = m->wy;

    for(c = nexttiled(startstack(desk)); c; c = nexttiled(nextstack(c)))
    {
        nw = m->ww - (c->bw * 2);
        nh = m->wh - (c->bw * 2);
        resize(c, nx, ny, nw, nh, 0);
    }
}

Desktop *
nextdesktop(Desktop *desk)
{
    return desk ? desk->next : desk;
}

Desktop *
prevdesktop(Desktop *desk)
{
    return desk ? desk->prev : desk;
}

void
raisefocus(Client *c)
{
    Desktop *desk = c->desktop;

    if(ISOVERRIDEREDIRECT(c) || desk->focus == c)
    {   return;
    }

    Client *sel = desk->sel;

    detachfocus(c);
    attachfocus(c);

    desk->sel = sel;
}

static XCBWindow
desktopbelow(Desktop *basedesk)
{
    Monitor *m;
    Desktop *desk;

    for(m = basedesk->mon; m; m = nextmonitor(m))
    {
        if(m == basedesk->mon)
        {   desk = nextdesktop(basedesk);
        }
        else
        {   desk = m->desktops;
        }

        for(; desk; desk = nextdesktop(desk))
        {
            Client *c = lastrstack(desk);

            if(!c || !ISDESKTOP(c))
            {   continue;
            }

            while(prevrstack(c) && ISDESKTOP(prevrstack(c)))
            {   c = prevrstack(c);
            }

            (void)ASSERT(c);

            return c->win;
        }
    }

    return XCB_NONE;
}

void
restackc(Desktop *desk, uint8_t force)
{
    const u16 mask = XCB_CONFIG_WINDOW_SIBLING|XCB_CONFIG_WINDOW_STACK_MODE;
    const bool selected = desk->mon == _wm.selmon;

    XCBWindowChanges wc = {0};

    Client *c = NULL;
    XCBWindow win;

    wc.sibling = XCB_NONE;
    wc.stack_mode = XCB_STACK_MODE_ABOVE;

    /* Dekstops can spawn more than one monitor, and break shit */
    for(c = laststack(desk); c && ISDESKTOP(c); c = prevstack(c))
    {
        win = c->win;

        if(force || !c->oldrank)
        {
            if(!wc.sibling)
            {   wc.sibling = desktopbelow(c->desktop);
            }

            if(wc.sibling)
            {   XCBConfigureWindow(_wm.dpy, win, mask, &wc);
            }
            else
            {   XCBLowerWindow(_wm.dpy, win);
            }
        }

        wc.sibling = win;
    }

    /* normal windwos */
    wc.sibling = _wm.wmcheckwin;
    wc.stack_mode = selected ? XCB_STACK_MODE_ABOVE : XCB_STACK_MODE_BELOW;

    c = selected ? laststack(desk) : startstack(desk);

    for(; c; c = selected ? prevstack(c) : nextstack(c))
    {
        /* skip desktops since we already handled them above */
        if(ISDESKTOP(c))
        {   goto SKIP;
        }

        win = c->win;
        /* optimizations */
        if(force || !c->oldrank)
        {
            XCBConfigureWindow(_wm.dpy, win, mask, &wc);

            Debug("Configured window: %s", c->netwmname ? c->netwmname : c->wmname ? c->wmname : "(null)");
        }
        wc.sibling = win;
SKIP:
        /* replace linked lists with current list */
        c->rprev = c->sprev;
        c->rnext = c->snext;
    }

    /* replace tail pointers for linked list to be accurate */

    desk->rstack = desk->stack;
    desk->rlast = desk->slast;

    /* update _NET_WM_CLIENT_LIST_STACKING */
    updateclientstackinglist();
}

static void
__update__LIS(Desktop *desk)
{
    Client *c, *p;
    size_t len = 0;

    for(c = startstack(desk); c; c = nextstack(c))
    {   c->oldrank = 0;
    }

    for(c = startstack(desk); c; c = nextstack(c))
    {
        /* Unattached clients have no previous node and
         * aren't the head of the previous stacking list.
         */
        if(!prevrstack(c) && c != startrstack(desk))
        {   continue;
        }

        size_t best = 0;

        for(p = prevrstack(c); p && best < len; p = prevrstack(p))
        {
            if(p->oldrank > best)
            {   best = p->oldrank;
            }
        }

        c->oldrank = best + 1;

        if(c->oldrank > len)
        {   len = c->oldrank;
        }
    }

    /* rebuild LIS */
    for(c = laststack(desk); c; c = prevstack(c))
    {
        if(len && c->oldrank == len)
        {   --len;
        }
        else
        {   c->oldrank = 0;
        }
    }
}

void
reorder(Desktop *desk)
{
    updatestackpriorityfocus(desk);
    MERGE_SORT_LINKED_LIST(Client, stackpriority, desk->stack, desk->slast, snext, sprev, 1, 0);
    __update__LIS(desk);
}

/* how to return.
 * reference point is c1.
 *
 * sort order is 1,2,3,4,5,6
 */
static inline bool
__stack_priority_helper_above(const u32 x1, const u32 x2)
{
    return !(x1 & x2);
}
/* how to return.
 * reference point is c1.
 *
 * sort order is 6,5,4,3,2,1
 */
static inline bool
__stack_priority_helper_below(const u32 x1, const u32 x2)
{
    return x1 & x2;
}

void
setdesktoplayout(Desktop *desk, uint8_t layout)
{
    if(layout >= LENGTH(layouts))
    {   return;
    }

    desk->olayout = desk->layout;
    desk->layout = layout;
}


static void
__normalize_stackpriority(u32 *ewmhflags, u16 *flags)
{
    struct
    StackPriorityRules
    {
        u32 required;
        u32 remove;
    };

    static const struct StackPriorityRules RULES[] =
    {
        /* docks sometimes have priority over above windows because they also set above
         * But docks shoudlnt be above windows that are above
         * basically ignore above if dock,
         */
        { WTypeFlagDock, WStateFlagAbove },
    };

    /* flags1 / flags 2 */
    static const struct StackPriorityRules RULES_CUSTOM[] =
    {
    };

    int i;

    for(i = 0; i < LENGTH(RULES); ++i)
    {
        if((*ewmhflags & RULES[i].required) == RULES[i].required)
        {   CLEARFLAG(*ewmhflags, RULES[i].remove);
        }
    }

    for(i = 0; i < LENGTH(RULES_CUSTOM); ++i)
    {
        if((*flags & RULES_CUSTOM[i].required) == RULES_CUSTOM[i].required)
        {   CLEARFLAG(*flags, RULES_CUSTOM[i].remove);
        }
    }
}

int
stackpriority(Client *c1, Client *c2)
{
    u32 ewmhflag1 = c1->ewmhflags;
    u32 floating1 = c1->desktop->layout == Floating;
    u16 flags1 = c1->flags;
    u16 rstacknum1 = c1->rstacknum;
    u32 ewmhflag2 = c2->ewmhflags;
    u32 floating2 = c2->desktop->layout == Floating;
    u16 flags2 = c2->flags;
    u16 rstacknum2 = c2->rstacknum;

    __normalize_stackpriority(&ewmhflag1, &flags1);
    __normalize_stackpriority(&ewmhflag2, &flags2);

    u32 ewmhflags = ewmhflag1 ^ ewmhflag2;
    u32 flags = flags1 ^ flags2;

    enum
    SpecialPriorityEnumIndex
    {
        ConstantFlag, NonContstantState, SpecialPriorityEnumIndexLAST
    };

    /* PRIORITY WHEN CHECKED: (IN ORDER)
     * HIGHEST [0]
     * MEDIUM  [1]
     * LOWEST  [2]
     */
    static const u32 BELOW_PRIORTY[] =
    {
        /* dekstop things are supposed to be at the bottom right next to root for some reason... */
        WTypeFlagDesktop,

        WStateFlagBelow,

        /* this is mostly because sometimes our code messes up a clients state,, and we need a way to look semi passable */
        WStateFlagHidden,
    };

    /* PRIORITY WHEN CHECKED: (IN ORDER)
     * HIGHEST [0]
     * MEDIUM  [1]
     * LOWEST  [2]
     */
    static const u32 ABOVE_PRIORITY[] =
    {
        WTypeFlagNotification,
        WStateFlagAbove,
        WTypeFlagDock,
        WTypeFlagSplash,
        WTypeFlagDialog,

        /* IF YOU CHANGE THIS YOU MUST GO TO __FLOAT__TYPE__IS__FLOATING and update the params for always floating */
    };
    /* PRIORITY WHEN CHECKED: (IN ORDER)
     * HIGHEST [0]
     * MEDIUM  [1]
     * LOWEST  [2]
     *
     * { CONSTANT_FLAG, NON_CONSTANT_CLIENT_CONDITION }
     */
    const u32 SPECIAL_PRIORITY[][SpecialPriorityEnumIndexLAST] =
    {
        { ClientFlagFloating, !floating1 && !floating2 },
    };

    int i;

    for(i = 0; i < LENGTH(BELOW_PRIORTY); ++i)
    {
        if(ewmhflags & BELOW_PRIORTY[i])
        {   return __stack_priority_helper_below(ewmhflag1, BELOW_PRIORTY[i]);
        }
    }
    for(i = 0; i < LENGTH(ABOVE_PRIORITY); ++i)
    {
        if(ewmhflags & ABOVE_PRIORITY[i])
        {   return __stack_priority_helper_above(ewmhflag1, ABOVE_PRIORITY[i]);
        }
    }

    /* These are Special flags, they require extra handling :( */
    for(i = 0; i < LENGTH(SPECIAL_PRIORITY); ++i)
    {
        if(flags & SPECIAL_PRIORITY[i][ConstantFlag] && SPECIAL_PRIORITY[i][NonContstantState])
        {   return __stack_priority_helper_above(flags1, SPECIAL_PRIORITY[i][ConstantFlag]);
        }
    }

    /* return correct focus order */
    return rstacknum1 > rstacknum2;
}

void
tile(Desktop *desk)
{
    const u16 nmaster = USGetSetting(&_cfg, MCount).data16[0];
    const float mfact = USGetSetting(&_cfg, MFact).dataf[0];
    const float bgwr = USGetSetting(&_cfg, GapRatio).dataf[0];

    i32 h, mw, my, ty;
    i32 n, i;
    i32 nx, ny;
    i32 nw, nh;

    Client *c = NULL;
    Monitor *m = desk->mon;

    n = 0;
    for(c = nexttiled(startstack(desk)); c; c = nexttiled(nextstack(c)), ++n);

    if(!n)
    {   return;
    }

    if(n > nmaster)
    {   mw = nmaster ? m->ww * mfact: 0;
    }
    else
    {   mw = m->ww;
    }

    i = my = ty = 0;
    for (c = nexttiled(startstack(desk)); c; c = nexttiled(nextstack(c)))
    {
        if (i < nmaster)
        {
            h = (m->wh - my) / (MIN(n, nmaster) - i);
            nx = m->wx;
            ny = m->wy + my;
            nw = mw - c->bw * 2;
            nh = h - c->bw * 2;

            nx += (nw - (nw * bgwr)) / 2;
            ny += (nh - (nh * bgwr)) / 2;
            nw *= bgwr;
            nh *= bgwr;

            resize(c, nx, ny, nw, nh, 0);

            my += h;
        }
        else
        {
            h = (m->wh - ty) / (n - i);
            nx = m->wx + mw;
            ny = m->wy + ty;
            nw = m->ww - mw - c->bw * 2;
            nh = h - c->bw * 2;

            nx += (nw - (nw * bgwr)) / 2;
            ny += (nh - (nh * bgwr)) / 2;
            nw *= bgwr;
            nh *= bgwr;

            resize(c, nx, ny, nw, nh, 0);

            ty += h;
        }
        ++i;
    }
}

void
updatedesktop(void)
{
    i32 base = _wm.selmon->desktops->num;
    i32 offset = _wm.selmon->desksel->num;

    i32 num = offset - base;

    if(unlikely(num < 0))
    {
        num = 0;
        Debug0("Desktop num is negative, FIXME");
    }

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetCurrentDesktop], XCB_ATOM_CARDINAL, 32, XCBPropModeReplace, (unsigned char *)&num, 1);
}

void
updatedesktopnames(void)
{
    /* the number below is arbitrary, but we doubt we will ever need more than that */
    enum { MAX_DIGITS = 32 };

    Desktop *desk;
    char buff[MAX_DIGITS];
    int length;

    char *unused = "";

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetDesktopNames], netatom[NetUtf8String], 8, XCBPropModeReplace, unused, 0);

    for(desk = _wm.selmon->desktops; desk; desk = nextdesktop(desk))
    {
        memset(buff, '\0', sizeof(buff));

        length = snprintf(buff, MAX_DIGITS - 1, "%d", desk->num);

        // replace with X if it fails for wahtever reason....
        if(length < 0)
        {
            buff[0] = 'X';
            buff[1] = '\0';
            length = 1;
        }

        ++length;

        XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetDesktopNames], netatom[NetUtf8String], 8, XCBPropModeAppend, buff, length);
    }
}

void
updatedesktopnum(void)
{
    i32 data = _wm.selmon->deskcount;
    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetNumberOfDesktops], XCB_ATOM_CARDINAL, 32, XCBPropModeReplace, (unsigned char *)&data, 1);
}

void
updatedesktopviewport(void)
{
    if(!_wm.selmon)
    {   return;
    }

    enum { x, y, data_spec = 2 };
    enum { NO_SUPPORT_LARGE_DESKTOPS = 0 };

    u32 count = (u32)_wm.selmon->deskcount * data_spec;
    u32 *data = malloc(count * sizeof(u32));

    if(!data)
    {
        DebugWarn("Failed to allocate memory for desktop viewport");
        return;
    }

    /* specs says that dekstop that dont support large dekstops need to be set as '0' */
    memset(data, NO_SUPPORT_LARGE_DESKTOPS, count * sizeof(u32));

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetDesktopViewport], XCB_ATOM_CARDINAL, 32, XCBPropModeReplace, (unsigned char *)data, count);
    free(data);
}

void
updatedesktopworkarea(void)
{
    enum { x, y, w, h, data_spec = 4 };

    i32 data[data_spec];

    /* The Window Manager SHOULD calculate this space by taking the current page minus space occupied by dock and panel windows,
     * as indicated by the _NET_WM_STRUT or _NET_WM_STRUT_PARTIAL properties set on client windows.
     *
     * Should? So basically no.
     * Reason: Apps should read this hint when designing their application *should*, doesnt mean they do though.
     *         Furthermore this simplifies things and apps trying to mess with our system a bit.
     */
    data[x] = _wm.selmon->mx;
    data[y] = _wm.selmon->my;
    data[w] = _wm.selmon->mw;
    data[h] = _wm.selmon->mh;

    u32 i;
    u16 desktops = _wm.selmon->deskcount;
    bool first = true;

    enum XCBPropertyMode mode;

    for(i = 0; i < desktops; ++i)
    {
        if(first)
        {
            mode = XCBPropModeReplace;
            first = false;
        }
        else
        {   mode = XCBPropModeAppend;
        }
        XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetWorkarea], XCB_ATOM_CARDINAL, 32, mode, (unsigned char *)data, data_spec);
    }
}

void
updatestackpriorityfocus(Desktop *desk)
{
    Client *c;
    int i = 0;
    bool showdecor = USGetSetting(&_cfg, UseDecorations).data8[0];

    for(c = startfocus(desk); c; c = nextfocus(c))
    {
        c->rstacknum = ++i;

        if(ISFLOATING(c) && DOCKED(c))
        {   setfloating(c, 0);
        }

        setshowdecor(c, showdecor);
    }
}

