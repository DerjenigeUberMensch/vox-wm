#include "client.h"
#include "desktop.h"
#include "floating.h"
#include "stacking.h"

#include "bar.h"
#include "main.h"
#include "monitor.h"
#include <xcb/xproto.h>

extern WM _wm;
extern UserSettings _cfg;
extern XCBAtom netatom[];


Client *
startrstack(void)
{   return _wm.rstack;
}

Client *
lastrstack(void)
{   return _wm.rlast;
}

Client *
startgfocus(void)
{   return _wm.gfocus;
}

Client *
lastgfocus(void)
{   return _wm.gflast;
}

Client *
prevrstack(Client *c)
{   return c ? c->rprev : NULL;
}

Client *
nextrstack(Client *c)
{   return c ? c->rnext : NULL;
}

Client *
prevgfocus(Client *c)
{   return c ? c->gfprev : NULL;
}

Client *
nextgfocus(Client *c)
{   return c ? c->gfnext : NULL;
}

void
detachrstack(Client *c)
{
    /* client thencically may not be in the current stack. but is in the stack on other iters
     * This just supresseds a DebugWarn()
     */
    if(!c || (!c->rprev && c != _wm.rstack))
    {   return;
    }

    __detach_helper(detachrstack, Client, c, _wm.rstack, rnext, rprev, _wm.rlast);

    c->oldrank = 0;
}

void
detachgfocus(Client *c)
{
    if(!c || (!c->gfprev && c != _wm.gfocus))
    {   return;
    }

    __detach_helper(detachgfocus, Client, c, _wm.gfocus, gfnext, gfprev, _wm.gflast);
}

static void
appendrstack(Client *c)
{
    Client *last = _wm.rlast;

    if(_wm.rlast)
    {
        __attach_after(last, c, rnext, rprev, _wm.rstack, _wm.rlast);
        return;
    }

    _wm.rstack = c;
    _wm.rlast = c;

    c->rprev = NULL;
    c->rnext = NULL;
}

void
appendgfocus(Client *c)
{
    Client *last = _wm.gflast;

    if(last)
    {
        __attach_after(last, c, gfnext, gfprev, _wm.gfocus, _wm.gflast);
        return;
    }

    _wm.gfocus = c;
    _wm.gflast = c;
    c->gfprev = NULL;
    c->gfnext = NULL;
}

void
raisegfocus(Client *c)
{
    if(!c || c == _wm.gfocus)
    {   return;
    }

    detachgfocus(c);

    c->gfprev = NULL;
    c->gfnext = _wm.gfocus;

    if(_wm.gfocus)
    {   _wm.gfocus->gfprev = c;
    }
    else
    {   _wm.gflast = c;
    }

    _wm.gfocus = c;
}

void
attachgfocusafter(Client *start, Client *after)
{
    if(!start || !after || start == after)
    {   return;
    }

    detachgfocus(after);

    __attach_after(start, after, gfnext, gfprev, _wm.gfocus, _wm.gflast);
}

void
attachgfocusbefore(Client *start, Client *before)
{
    if(!start || !before || start == before)
    {   return;
    }

    detachgfocus(before);

    __attach_before(start, before, gfnext, gfprev, _wm.gfocus, _wm.gflast, raisegfocus);
}

static void
updateglobalfocusranks(void)
{
    Client *c;
    size_t i = 0;

    for(c = startgfocus(); c; c = nextgfocus(c))
    {   c->rstacknum = ++i;
    }
}

void
arrange2(Desktop **desks, size_t count)
{
    size_t i;

    for(i = 0; i < count; ++i)
    {
        if(desks[i])
        {   reorder(desks[i]);
        }
    }

    restackc(NULL, 0);

    for(i = 0; i < count; ++i)
    {
        if(desks[i])
        {
            arrangedesktop(desks[i]);
            updatebars(desks[i]);
        }
    }
}

void
arrangedesktop(Desktop *desk)
{
    if(unlikely(desk->layout >= LENGTH(layouts)))
    {   return;
    }

    if(layouts[desk->layout].arrange)
    {   (layouts[desk->layout].arrange)(desk);
    }
}

void
arrangemon(Monitor *mon)
{
    if(ASSERT(mon->desksel))
    {   arrange(mon->desksel);
    }
}

void
arrangemons(void)
{
    Monitor *m;

    /* sort selected desktops */

    for(m = _wm.mons; m; m = m->next)
    {
        if(ASSERT(m->desksel))
        {   reorder(m->desksel);
        }
    }

    restackc(NULL, 0);

    for(m = _wm.mons; m; m = m->next)
    {
        if(ASSERT(m->desksel))
        {
            arrangedesktop(m->desksel);
            updatebars(m->desksel);
        }
    }
}

static void
__init__global__stack(bool reverse)
{
    Monitor *m;
    Desktop *desk;

    for(m = _wm.mons; m; m = m->next)
    {
        desk = m->desksel;

        if(!desk)
        {   continue;
        }

        if(reverse)
        {   desk->saveptr = laststack(desk);
        }
        else
        {   desk->saveptr = startstack(desk);
        }
    }
}

static Client *
__pop__stack(u8 reverse)
{
    Monitor *m;

    Desktop *winner;

    Client *c;
    Client *best;

    winner = NULL;
    best = NULL;

    reverse = !!reverse;

    for(m = _wm.mons; m; m = m->next)
    {
        if(!ASSERT(m->desksel))
        {   continue;
        }

        c = m->desksel->saveptr;

        if(!c)
        {   continue;
        }

        if(!best || (reverse != (!!stackpriority(best, c))))
        {
            best = c;
            winner = m->desksel;
        }
    }

    if(winner)
    {
        if(reverse)
        {   winner->saveptr = prevstack(best);
        }
        else
        {   winner->saveptr = nextstack(best);
        }
    }

    return best;
}

static void
__clear__rstack(void)
{
    Client *c;
    Client *next;

    for(c = _wm.rstack; c; c = next)
    {
        next = nextrstack(c);

        c->rprev = NULL;
        c->rnext = NULL;
    }

    _wm.rstack = NULL;
    _wm.rlast = NULL;
}

/* TODO: This is O(n^2)*/
static void
__update_LIS(void)
{
    Client *c;
    Client *p;
    size_t len;

    len = 0;

    /* reset prior runs */
    for(c = _wm.rstack; c; c = nextrstack(c))
    {   c->oldrank = 0;
    }

    /* reset global rankings */

    __init__global__stack(false);

    while((c = __pop__stack(false)))
    {   c->oldrank = 0;
    }

    __init__global__stack(false);

    /* assign rankings */

    while((c = __pop__stack(false)))
    {
        /* client was not in global stack */
        if(!prevrstack(c) && c != _wm.rstack)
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
    __init__global__stack(true);

    while((c = __pop__stack(true)))
    {
        if(len && c->oldrank == len)
        {   --len;
        }
        else
        {   c->oldrank = 0;
        }
    }
}

/* TODO: Add skew heap */
void
restack(Desktop *desktop)
{
    if(desktop)
    {   reorder(desktop);
    }

    restackc(desktop, 0);
}

void
restackf(Desktop *desktop)
{
    if(desktop)
    {   reorder(desktop);
    }

    restackc(desktop, 1);
}

void
restackc(Desktop *desk, uint8_t force)
{
    /* TODO: Rewrite code to not need desk, fallback incase something breaks...*/
    (void)desk;

    //force = 1;

    const u16 mask = XCB_CONFIG_WINDOW_SIBLING | XCB_CONFIG_WINDOW_STACK_MODE;

    XCBWindowChanges wc = {0};

    Client *c;

    if(!force)
    {   __update_LIS();
    }

    /* LIST finished using the preivous stack */
    __clear__rstack();

    wc.stack_mode = XCB_STACK_MODE_BELOW;
    wc.sibling = _wm.wmcheckwin;

    __init__global__stack(false);

    while((c = __pop__stack(false)))
    {
        if(force || !c->oldrank)
        {
            XCBConfigureWindow(_wm.dpy, c->win, mask, &wc);

            Debug("Configured window [%s]", c->netwmname ? c->netwmname : c->wmname ? c->wmname : "(null)");
        }

        wc.sibling = c->win;

        /* record the newly implaced global stack order*/
        appendrstack(c);
    }

    updateclientstackinglist();
}

void
reorder(Desktop *desk)
{
    updateglobalfocusranks();
    updatestackpriorityfocus(desk);

    MERGE_SORT_LINKED_LIST(Client, stackpriority, desk->stack, desk->slast, snext, sprev, 1, 0);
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

    bool float1 = floating1 || (flags1 & ClientFlagFloating);
    bool float2 = floating2 || (flags2 & ClientFlagFloating);

    if(float1 != float2)
    {   return !float1;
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
updatestackpriorityfocus(Desktop *desk)
{
    Client *c;
    bool showdecor = USGetSetting(&_cfg, UseDecorations).data8[0];

    for(c = startfocus(desk); c; c = nextfocus(c))
    {
        if(ISFLOATING(c) && DOCKED(c))
        {   setfloating(c, 0);
        }

        setshowdecor(c, showdecor);
    }
}
