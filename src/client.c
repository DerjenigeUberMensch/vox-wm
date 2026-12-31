#include "client.h"
#include <string.h>
#include <math.h> /* fabsf() */
#include <xcb/xproto.h>

#include "XCB-TRL/xcb_trl.h"

#include "XCB-TRL/xcb_trl_types.h"
#include "XCB-TRL/xcb_winutil.h"
#include "desktop.h"
#include "keybind/keybinds.h"
#include "main.h"
#include "hashing.h"
#include "getprop.h"
#include "bar.h"
#include "decorations.h"
#include "monitor.h"
#include "settings.h"
#include "util.h"
#include "floating.h"
#include "xerror.h"


extern WM _wm;
extern UserSettings _cfg;
extern XCBAtom netatom[];
extern XCBAtom wmatom[];
extern XCBAtom gtkatom[];
extern XCBAtom motifatom;


/* Macro definitions */

u16 OLDWIDTH(Client *c)         { return (c->oldw + (c->oldbw * 2)); }
u16 OLDHEIGHT(Client *c)        { return (c->oldh + (c->oldbw * 2)); }
u16 WIDTH(Client *c)            { return (c->w + (c->bw * 2)); }
u16 HEIGHT(Client *c)           { return (c->h + (c->bw * 2)); }
/* Our custom states */
u32 ISALWAYSONTOP(Client *c)    { return c->ewmhflags & WStateFlagAbove; }
u32 ISALWAYSONBOTTOM(Client *c) { return c->ewmhflags & WStateFlagBelow; }
u32 WASFLOATING(Client *c)      { return c->flags & ClientFlagWasFloating; }
u32 ISFLOATING(Client *c)       { return c->flags & ClientFlagFloating; }
u32 ISOVERRIDEREDIRECT(Client *c) { return c->flags & ClientFlagOverrideRedirect; }
u32 ISBYPASSCOMPOSITOR(Client *c) { return c->flags & ClientFlagBypassCompositor; }
u32 ISNOPREFERENCECOMPOSITOR(Client *c) { return c->flags & ClientFlagNoPreferenceCompositor; }
u32 KEEPFOCUS(Client *c)        { return c->flags & ClientFlagKeepFocus; }
u32 DISABLEBORDER(Client *c)    { return c->flags & ClientFlagDisableBorder; }

Client *REMOVECLIENTREFERENCES(Client *c)
                                {
                                    detachcompletely(c);
                                    detachrstack(c);
                                    detachgfocus(c);
                                    delclienthash(c->win);
                                    delclienthash(c->decor->win);
                                    return c;
                                }
u32 ISURGENT(Client *c)         { return c->ewmhflags & WStateFlagDemandAttention; }
/* flag */
u32 NEVERFOCUS(Client *c)       { return c->ewmhflags & WStateFlagNeverFocus; }
/* client state
 * taken from i3,
 * polybar kinda sucks at us grabbing their buttons, so we choose to never focus "dock" (generally statusbars) type windows.
 * What does polybar do?:
 * It used to break the whole WM, but that was mitagated from another i3 feature of replay pou32ing only the main button(s).
 * Now its only unusable if grabbuttons(), twice, basically the "focus" part of grabbuttons(), which is undisireable.
 *
 * OKAY SO apaprntly polybar grabs its own buttons for jackshit all, and is why it breaks, doing  ISDOCK() for now....
 *
 */
u32 NEVERHOLDFOCUS(Client *c)   { return (NEVERFOCUS(c) && !HASWMTAKEFOCUS(c)) || ISBAR(c); }
u32 CANFOCUS(Client *c)         { return ISVISIBLE(c) && !NEVERHOLDFOCUS(c) && !ISDESKTOP(c); }

u32 ISMAPPED(Client *c)         { return c->flags & ClientFlagMapped; }
u32 SHOWDECOR(Client *c)        { return c->flags & ClientFlagShowDecor; }
u32 ISSELECTED(Client *c)       { return c->desktop->sel == c; }

/* EWMH Window types */
u32 ISDESKTOP(Client *c)        { return c->ewmhflags & WTypeFlagDesktop; }
u32 ISDOCK(Client *c)           { return c->ewmhflags & WTypeFlagDock; }
u32 ISTOOLBAR(Client *c)        { return c->ewmhflags & WTypeFlagToolbar; }
u32 ISMENU(Client *c)           { return c->ewmhflags & WTypeFlagMenu; }
u32 ISUTILITY(Client *c)        { return c->ewmhflags & WTypeFlagUtility; }
u32 ISSPLASH(Client *c)         { return c->ewmhflags & WTypeFlagSplash; }
u32 ISDIALOG(Client *c)         { return c->ewmhflags & WTypeFlagDialog; }
u32 ISDROPDOWNMENU(Client *c)   { return c->ewmhflags & WTypeFlagDropdownMenu; }
u32 ISPOPUPMENU(Client *c)      { return c->ewmhflags & WTypeFlagPopupMenu; }
u32 ISTOOLTIP(Client *c)        { return c->ewmhflags & WTypeFlagTooltip; }
u32 ISNOTIFICATION(Client *c)   { return c->ewmhflags & WTypeFlagNotification; }
u32 ISCOMBO(Client *c)          { return c->ewmhflags & WTypeFlagCombo; }
u32 ISDND(Client *c)            { return c->ewmhflags & WTypeFlagDnd; }
u32 ISNORMAL(Client *c)         { return c->ewmhflags & WTypeFlagNormal; }
u32 ISMAPICONIC(Client *c)      { return c->ewmhflags & WStateFlagMapIconic; }
u32 ISMAPNORMAL(Client *c)      { return !ISMAPICONIC(c); }
/* EWMH Window states */
u32 ISMODAL(Client *c)          { return c->ewmhflags & WStateFlagModal; }
u32 ISSTICKY(Client *c)         { return c->ewmhflags & WStateFlagSticky; }
/* DONT USE */
u32 ISMAXIMIZEDVERT(Client *c)  { return c->ewmhflags & WStateFlagMaximizedVert; }
/* DONT USE */
u32 ISMAXIMIZEDHORZ(Client *c)  { return c->ewmhflags & WStateFlagMaximizedHorz; }
u32 ISSHADED(Client *c)         { return c->ewmhflags & WStateFlagShaded; }
u32 SKIPTASKBAR(Client *c)      { return c->ewmhflags & WStateFlagSkipTaskbar; }
u32 SKIPPAGER(Client *c)        { return c->ewmhflags & WStateFlagSkipPager; }
u32 ISHIDDEN(Client *c)         { return c->ewmhflags & WStateFlagHidden; }
u32 ISFULLSCREEN(Client *c)     { return c->ewmhflags & WStateFlagFullscreen; }
u32 ISABOVE(Client *c)          { return c->ewmhflags & WStateFlagAbove; }
u32 ISBELOW(Client *c)          { return c->ewmhflags & WStateFlagBelow; }
u32 DEMANDSATTENTION(Client *c) { return c->ewmhflags & WStateFlagDemandAttention; }
u32 ISFOCUSED(Client *c)        { return c->ewmhflags & WStateFlagFocused; }
u32 WSTATENONE(Client *c)       { return (c->ewmhflags & ~WStateFlagFocused) == 0; }
/* WM Protocol */
u32 HASWMTAKEFOCUS(Client *c)   { return c->ewmhflags & WStateFlagWMTakeFocus; }
u32 HASWMSAVEYOURSELF(Client *c){ return c->ewmhflags & WStateFlagWMSaveYourself; }
u32 HASWMDELETEWINDOW(Client *c){ return c->ewmhflags & WStateFlagWMDeleteWindow; }

/* STRUT */
u32 HASSTRUT(Client *c)          {
                                    int i;

                                    const uint16_t *strutdepth = c->strutdepth;
                                    const uint16_t *strutstart = c->strutstart;
                                    const uint16_t *strutend = c->strutend;

                                    u32 result = 0;

                                    /* idk man */
                                    for(i = 0; i < WMStrutDirectionLAST; i++)
                                    {
                                        if(strutdepth[i] && strutstart[i] <= strutend[i])
                                        {
                                            result = 1;
                                            break;
                                        }
                                    }

                                    return result;
                                 }
u32 OVERLAPSCLIENT(Client *c1, Client *c2)
                                {
                                    if(c1 == c2)
                                    {   return false;
                                    }

                                    if(!ISVISIBLE(c1) || !ISVISIBLE(c2))
                                    {   return false;
                                    }

                                    const i32 x1 = c1->x;
                                    const i32 y1 = c1->y;
                                    const i32 w1 = WIDTH(c1);
                                    const i32 h1 = HEIGHT(c1);

                                    const i32 x2 = c2->x;
                                    const i32 y2 = c2->y;
                                    const i32 w2 = WIDTH(c2);
                                    const i32 h2 = HEIGHT(c2);

                                    return x1 < x2 + w2 && x2 < x1 + w1 && y1 < y2 + h2 && y2 < y1 + h1;
                                }
u32 OCCLUDESCLIENT(Client *c1, Client *c2)
                                {
                                    /* TODO */
                                    return 0;
                                }

void
applygravity(const enum XCBBitGravity gravity, int32_t *x, int32_t *y, const uint32_t w, const uint32_t h, const uint32_t bw)
{
    /* im a dumbass */
    switch(gravity)
    {
        case XCBNorthGravity:
            *x += w >> 1;
            *y -= bw;
            break;
        /* ICCCM standard states that we should assume XCBNorthWestGravity if gravity not set */
        default:
            /* FALLTHROUGH */
        case XCBForgetGravity:
            /* FALLTHROUGH */
        case XCBNorthWestGravity:
            *x -= bw;
            *y -= bw;
            break;
        case XCBNorthEastGravity:
            *x += w + bw;
            *y -= bw;
            break;
        case XCBWestGravity:
            *x -= bw;
            *y += h >> 1;
            break;
        case XCBEastGravity:
            *x += w + bw;
            *y += h >> 1;
            break;
        case XCBSouthWestGravity:
            *x -= bw;
            *y += h + bw;
            break;
        case XCBSouthEastGravity:
            *x += w + bw;
            *y += h + bw;
            break;
        case XCBSouthGravity:
            *x += w >> 1;
            *y += h + bw;
            break;
        case XCBCenterGravity:
            *x += w >> 1;
            *y += h >> 1;
            break;
        case XCBStaticGravity:
            /* Im not sure how to implement this, but it seems that this only applies to framed windows, (reparented).
             * And would simply just not move them relative to the frame? unless requests to move or something.
             * But since frames arent implemented this doesnt really do anything
             */
            Debug0("Static gravity present?");
            break;
    }
}

uint8_t
applysizehints(Client *c, i32 *x, i32 *y, i32 *width, i32 *height, uint8_t interact)
{
    u8 baseismin;
    const Monitor *m = c->desktop->mon;

    *width = CLAMP(*width, 1, UINT16_MAX);
    *height = CLAMP(*height, 1, UINT16_MAX);

    /* Desktops own their geomerty, including spans acxross mo-nitors
     */
    if(ISDESKTOP(c))
    {   return *x != c->x || *y != c->y || *width != c->w || *height != c->h;
    }

    if (interact)
    {
        if (*x > _wm.sw)
        {   *x = _wm.sw - WIDTH(c);
        }
        if (*y > _wm.sh)
        {   *y = _wm.sh - HEIGHT(c);
        }
        if (*x + *width + (WIDTH(c) - c->w) < 0)
        {   *x = 0;
        }
        if (*y + *height + (HEIGHT(c) - c->h) < 0)
        {   *y = 0;
        }
    }
    else
    {
        if (*x >= m->wx + m->ww)
        {   *x = m->wx + m->ww - WIDTH(c);
        }
        if (*y >= m->wy + m->wh)
        {   *y = m->wy + m->wh - HEIGHT(c);
        }
        if (*x + *width + (WIDTH(c) - c->w) <= m->wx)
        {   *x = m->wx;
        }
        if (*y + *height + (HEIGHT(c) - c->h) <= m->wy)
        {   *y = m->wy;
        }
    }

    /* see last two sentences in ICCCM 4.1.2.3 */
    baseismin = c->basew == c->minw && c->baseh == c->minh;
    /* temporarily remove base dimensions */
    if (!baseismin)
    {
        *width  -= c->basew;
        *height -= c->baseh;
    }
    /* adjust for aspect limits */
    if (c->mina > 0 && c->maxa > 0)
    {
        if(*height > 0 && c->maxa < (float)*width / *height)
        {   *width = *height * c->maxa + 0.5;
        }

        else if (*width > 0 && c->mina < (float)*height / *width)
        {   *height = *width * c->mina + 0.5;
        }
    }
    /* increment calculation requires this */
    if (baseismin)
    {
        *width  -= c->basew;
        *height -= c->baseh;
    }
    /* adjust for increment value */
    if (c->incw)
    {   *width -= *width % c->incw;
    }
    if (c->inch)
    {   *height -= *height % c->inch;
    }
    /* restore base dimensions */
    *width = MAX(*width + c->basew, c->minw);
    *height = MAX(*height + c->baseh, c->minh);
    if (c->maxw)
    {   *width = MIN(*width, c->maxw);
    }
    if (c->maxh)
    {   *height = MIN(*height, c->maxh);
    }

    *width = CLAMP(*width, 1, UINT16_MAX);
    *height = CLAMP(*height, 1, UINT16_MAX);

    return *x != c->x || *y != c->y || *width != c->w || *height != c->h;
}

void
centerclient(Client *c)
{
    Monitor *m = c->desktop->mon;

    u8 smartresize = USGetSetting(&_cfg, SmartResizing).data8[0];
    f32 bias = USGetSetting(&_cfg, CenteringBias).dataf[0];

    i32 x;
    i32 y;

    x = m->wx + (m->ww - WIDTH(c)) / 2;
    y = m->wy + (m->wh - HEIGHT(c)) / 2;

    if(smartresize)
    {
        i32 w = c->w;
        i32 h = c->h;

        if(unlikely(h == 0))
        {   h = 1;
        }

        f32 aspect = (float)w / h;
        f32 square_aspect = 1.0f;
        f32 sensitivity = .01f;
        f32 maxbias = .085f;

        bias += (aspect - square_aspect) * sensitivity;
        bias = CLAMP(bias, 0.0f, maxbias);

        f32 ratio = (f32)HEIGHT(c) / MAX(m->wh, 1);
        f32 scale = CLAMP((1.0f - ratio) * 2.0f, 0.0f, 1.0f);

        bias *= scale;

        y -= (HEIGHT(c) * bias);

        if(HEIGHT(c) <= m->wh)
        {   y = MAX(y, m->wy);
        }
    }

    resizemove(c, x, y, !!smartresize);
}

void
cleanupclient(Client *c)
{
    cleanupdecoration(c->decor);

    free(c->wmname);
    free(c->netwmname);
    free(c->classname);
    free(c->instancename);
    free(c->icon);
    free(c);
    c = NULL;
}

void
clientinitcolormap(Client *c, XCBGetWindowAttributes *wa)
{
    if(wa)
    {
        c->colormap = 0;
        updatecolormap(c, wa->colormap);
    }
}

void
clientinitnetwmdesktop(Client *c, XCBWindowProperty *netwmdesktopreply)
{
    /* desktops have special previleages */
    if(ISDESKTOP(c))
    {
        Monitor *desktopmon = recttomon(c->x, c->y, c->w, c->h);

        if(desktopmon)
        {   c->desktop = desktopmon->desksel;
        }

        setsticky(c, 1);

        return;
    }

    if(!netwmdesktopreply)
    {   return;
    }

    /* window does not contain a desktop property but did ping back to say it didnt */
    if(netwmdesktopreply->type == XCB_ATOM_NONE || netwmdesktopreply->format == 0 || netwmdesktopreply->value_len == 0)
    {   return;
    }

    if(netwmdesktopreply->type != XCB_ATOM_CARDINAL)
    {
        DebugWarn("Reply is using invalid type");
        return;
    }

    if(netwmdesktopreply->format != 32)
    {
        DebugWarn("Reply is using invalid format");
        return;
    }

    if(netwmdesktopreply->value_len != 1)
    {
        DebugWarn("Reply is using invalid value length");
        return;
    }

    if(netwmdesktopreply->bytes_after != 0)
    {
        DebugWarn("Reply has extra bytes after the expected value");
        return;
    }

    const u32 *desktop = XCBGetPropertyValue(netwmdesktopreply);

    if(!desktop)
    {
        DebugWarn("Failed to get desktop property value");
        return;
    }

    const u32 deskclean = *desktop;

    if(checksticky(deskclean))
    {   setsticky(c, 1);
    }
    else if(deskclean <= UINT16_MAX)
    {
        Desktop *desk = desktopnumindextodesktop(c->desktop->mon, (u16)deskclean);

        if(desk)
        {
            setsticky(c, 0);
            c->desktop = desk;
        }
    }
    else
    {   DebugError("Client attempted to set an invalid desktop value");
    }
}

void
clientinitdecor(Client *c, u32 inputmask)
{
    XCBSelectInput(_wm.dpy, c->decor->win, inputmask);
    decorationupdate(c->decor, c);
}

void
clientinitfloat(Client *c, u32 sizehints)
{
    if(DOCKEDINITIAL(c))
    {   return;
    }

    const u32 pos = sizehints & (XCB_SIZE_HINT_US_POSITION | XCB_SIZE_HINT_P_POSITION);
    const bool usepos = pos == XCB_SIZE_HINT_US_POSITION || c->x != 0 || c->y != 0;

    if(!SHOULDBEFLOATING(c, usepos))
    {   return;
    }

    if(!ISFLOATING(c))
    {   setfloating(c, 1);
    }
}


void
clientinitgeom(Client *c, XCBWindowGeometry *wg)
{
    /* Give initial values. */
    c->x = c->oldx = 0;
    c->y = c->oldy = 0;

    c->w = c->oldw = _wm.selmon->ww;
    c->h = c->oldh = _wm.selmon->wh;

    c->bw = 0; /* TODO */

    /* If we got attributes apply them. */
    if(wg)
    {
        /* init geometry */
        c->x = c->oldx = wg->x;
        c->y = c->oldy = wg->y;
        c->w = c->oldw = wg->width;
        c->h = c->oldh = wg->height;
        c->oldbw = wg->border_width;

        /* if no specified border width default to our own. */
        if(wg->border_width)
        {   c->bw = wg->border_width;
        }
    }
}

void
clientinitmapstate(Client *c, XCBGetWindowAttributes *wa)
{
    if(wa)
    {
        switch(wa->map_state)
        {
            case XCBIsViewable:
                setmapstate(c, WMMapStateMapped);
                break;
            /* Unviewable is when parent is unmapped, but implementation wise we can treat this as unmapped.
             * as there is no real difference in terms of error generated from certain operations...
             * and this isnt particulary useful regardless...
             */
            case XCBIsUnviewable:
            case XCBIsUnmapped:
            default:
                setmapstate(c, WMMapStateUnmapped);
                break;
        }
    }
}

void
clientinitmon(Client *c, bool mapped)
{
    Monitor *m;
    Desktop *desk;

    /* TODO: finish this */
    (void)mapped;

    /* alot of clents spawn in before setting their coords because of course they do
     * This should be handled in CENTERCLIENT()
     */
    if(c->x == 0 && c->y == 0)
    {   goto FALLBACK;
    }

    m = recttomon(c->x, c->y, c->w, c->h);

    if(m)
    {   desk = m->desksel;
    }
    else
    {
FALLBACK:
        desk = _wm.selmon->desksel;
    }

    c->desktop = desk;
}

/*
 * README:
 * For any future devs who are having trouble with Audacity spawning on the inccorect monitor.
 * Audacity does centering then some position checks and a whole bunch of stuff that is uncessary
 * Which result in the splash screen sapwnign on the same monitor every startup even if it should be elsewhere.
 * It also restores its prior position based on the saved geometry and doesnt respect the current monitor.
 * This is annoying because its a X11 race that they apparntly just ignore, and is not linux specific.
 */
void
clientinitpos(Client *c, XCBWindow trans, uint32_t sizehints)
{
    (void)ASSERT(c->desktop);

    Monitor *m;
    u32 pos;

    m = c->desktop->mon;
    pos = (XCB_SIZE_HINT_US_POSITION | XCB_SIZE_HINT_P_POSITION);

    DebugLog("Client initial position: (%d, %d)", c->x, c->y);

    /* trans can change monitor */
    if(trans)
    {
        if(SHOULDCENTER(c))
        {   centerclient(c);
        }
    }
    /* I KNEW GTK WAS BULLSHITING ME, AND EVERYBODY WAS TRYING TO MAKE ME FEEL LIKE I WAS LOSING MY MIND */
    if((sizehints & pos) == pos)
    {   goto AUTOPLACE;
    }
    /* user specified some position through the app so make sure it on the right monitor
     */
    if(sizehints & XCB_SIZE_HINT_US_POSITION)
    {
        if(c->x != 0 || c->y != 0)
        {
            Monitor *tmpm = recttomon(c->x, c->y, c->w, c->h);

            if(tmpm != m && tmpm)
            {
                c->desktop = tmpm->desksel;

                DebugWarn("Client is on a different monitor than expected");
            }
        }
    }
    /* Some toolkits set the position hint, but don't actually set the position resulting in (0, 0) being the default position
     * Most of the times this doesnt matter since the client will be big enough to be considered 'DOCKED'
     * But sometimes dialog boxes are too small and need to be centered.
     * fucking gtk bro no fixes since 2021
     */
    else if(sizehints & XCB_SIZE_HINT_P_POSITION)
    {   goto AUTOPLACE;
    }
    /* some apps delegate all the fucking work to the WM because that is a smart idea
     * alacritty....
     */
    else
    {
AUTOPLACE:
        if(SHOULDCENTER(c))
        {
            /* Client just wants us to position it cause yeah thats good app design */

            Monitor *sel = _wm.selmon;

            if(m != sel && m)
            {
                DebugLog("Swawpped monitor to selmon because it specified no position hints");

                c->desktop = sel->desksel;
            }

            DebugLog("Centering client as it has no position hints");
            centerclient(c);
        }
    }
}

uint32_t
clientinitsizehints(Client *c, XCBSizeHints *size)
{
    if(!size)
    {   return 0;
    }

    updatesizehints(c, size);

    /* Apparntly ICCM 2.0 said these numbers are now padding, and not to use them.
     * The only reason they exist suppodely is for backwards compatibility
     * But the flags still mean something????
     * So I guess TODO: Ignore our system of resizing when a flag is inplace.
     * https://xorg.freedesktop.org/archive/X11R7.7/doc/xorg-docs/icccm/icccm.pdf
     */
    (void)size->x;
    (void)size->y;
    (void)size->width;
    (void)size->height;

    /* historically geom was meant to skip a resize but since resize had optimizations to skip it... this doesnt matter anymore. */
    /* u8 geom = 0; */

    /* check for resize flags */

    /* US -> User Defined is more important than P -> Program Defined */
    if(size->flags & XCB_SIZE_HINT_US_SIZE)
    {
    }
    else if(size->flags & XCB_SIZE_HINT_P_SIZE)
    {
    }
    /* US -> User Defined is more important than P -> Program Defined */
    if(size->flags & XCB_SIZE_HINT_US_POSITION)
    {
    }
    else if(size->flags & XCB_SIZE_HINT_P_POSITION)
    {
    }

    /* apply contraints */
    resize(c, c->x, c->y, c->w, c->h, 1);

    return size->flags & (XCB_SIZE_HINT_US_SIZE|XCB_SIZE_HINT_P_SIZE|XCB_SIZE_HINT_US_POSITION|XCB_SIZE_HINT_P_POSITION);
}

void
clientinitwmhints(Client *c, XCBWMHints *wmh)
{
    if(!wmh)
    {   return;
    }

    if(wmh->flags & XCB_WM_HINT_STATE)
    {
        switch (wmh->initial_state)
        {
            case XCB_WINDOW_ICONIC_STATE:
                setwtypemapiconic(c, 1);
                break;
            case XCB_WINDOW_WITHDRAWN_STATE:
                Debug0("Window is 'withdrawn' this is not handled by the window manager.");
                break;
            case XCB_WINDOW_NORMAL_STATE:
                setwtypemapnormal(c, 1);
                break;
            default:
                break;
        }
    }

    updatewmhints(c, wmh);
}

void
clientinitwtype(Client *c, XCBWindowProperty *windowtypereply)
{
    if(windowtypereply && windowtypereply->type == XCB_ATOM_ATOM && windowtypereply->format == 32)
    {
        XCBAtom *data = XCBGetPropertyValue(windowtypereply);
        uint32_t ATOM_LENGTH = 0;
        XCBGetPropertyValueLength(windowtypereply, sizeof(XCBAtom), &ATOM_LENGTH);
        updatewindowtypes(c, data, ATOM_LENGTH);
    }
}

void
clientinitwstate(Client *c, XCBWindowProperty *windowstatereply)
{
    if(windowstatereply && windowstatereply->type == XCB_ATOM_ATOM && windowstatereply->format == 32)
    {
        XCBAtom *data = XCBGetPropertyValue(windowstatereply);
        uint32_t ATOM_LENGTH = 0;
        XCBGetPropertyValueLength(windowstatereply, sizeof(XCBAtom), &ATOM_LENGTH);
        updatewindowstates(c, data, ATOM_LENGTH);
    }
}

void
clientinittrans(Client *c, XCBWindow trans)
{
    Client *t;

    if(trans && (t = wintoclient(trans)))
    {   c->desktop = t->desktop;
    }
}

void
configure(Client *c)
{
    XCBEvent ev = {0};
    XCBConfigureNotifyEvent *ce = &ev.xconfigure;

    ce->response_type = XCB_CONFIGURE_NOTIFY;
    ce->event = c->win;
    ce->window = c->win;
    ce->x = c->x;
    ce->y = c->y;
    ce->width = c->w;
    ce->height = c->h;
    ce->border_width = c->bw;
    ce->above_sibling = XCBNone;
    ce->override_redirect = False;
    XCBSendEvent(_wm.dpy, c->win, False, XCB_EVENT_MASK_STRUCTURE_NOTIFY, (const char *)&ev);
}

Client *
createclient(void)
{
    /* This uses calloc as we are currently testing stuff, but we will juse malloc and zero it out later in production*/
    Client *c = calloc(1, sizeof(Client ));
    Decoration *decor = createdecoration();
    if(!c || !decor)
    {
        DebugWarn("Could not allocate memory for client (OutOfMemory).");
        free(c);

        if(decor)
        {   cleanupdecoration(decor);
        }

        return NULL;
    }

    c->decor = decor;
    c->x = c->y = 0;
    c->w = c->h = 0;
    c->oldx = c->oldy = 0;
    c->oldw = c->oldh = 0;
    c->ewmhflags = 0;
    c->bw = c->oldbw = 0;
    c->bcol = 0;
    c->win = 0;
    c->mina = c->maxa = 0;
    c->basew = c->baseh = 0;
    c->incw = c->inch = 0;
    c->maxw = c->maxh = 0;
    c->pid = 0;
    c->desktop = NULL;
    c->wmname = NULL;
    c->netwmname = NULL;
    c->classname = NULL;
    c->instancename = NULL;
    c->rstacknum = 0;

    c->next = c->prev = NULL;
    c->fnext = c->fprev = NULL;
    c->rnext = c->rprev = NULL;
    c->snext = c->sprev = NULL;
    c->gfprev = c->gfnext = NULL;
    return c;
}

void
deiconify(Client *c)
{
    if(!ISMAPICONIC(c))
    {   return;
    }

    setwtypemapnormal(c, 1);
    sethidden(c, 0);

    setclientstate(c, XCB_WINDOW_NORMAL_STATE);

    showhide(c);

    XCBMapWindow(_wm.dpy, c->win);
}

void
focus(Client *c)
{
    c = focusrealize(c);

    /* DO NOT PUT above C because selmon may change and desk may change */
    Monitor *selmon = _wm.selmon;
    Desktop *desk = selmon->desksel;

    if(desk->sel && desk->sel != c)
    {   unfocus(desk->sel, 0);
    }

    if(c)
    {
        if(ISURGENT(c))
        {   seturgent(c, 0);
        }

        grabbuttons(c, 1);
        updatebordercol(c);
        setfocus(c);

        (void)ASSERT(c->desktop == desk);
    }
    else
    {   unfocus(NULL, 1);
    }

    desk->sel = c;
    /* Debug("Attempted to Focus: [%d]", c ? c->win : 0); */
}

Client *
focusrealize(Client *c)
{
    Monitor *selmon = c ? c->desktop->mon : _wm.selmon;

    if(!ASSERT(selmon))
    {
        DebugError("No selected monitor found.");
        return NULL;
    }

    Desktop *desk = selmon->desksel;

    if(!c || !CANFOCUS(c))
    {
        for(c = startfocus(desk); c && !CANFOCUS(c); c = nextfocus(c));
    }

    if(c)
    {
        if(c->desktop->mon != _wm.selmon)
        {
            DebugLog("Switched Monitor");
            setmonsel(c->desktop->mon);
        }

        if(c->desktop != _wm.selmon->desksel)
        {
            DebugLog("Switched Desktop");
            setdesktopsel(_wm.selmon, c->desktop);
        }

        raisefocus(c);
    }

    /* Used for focus debugging irrelavent otherwise, currently commented for that reason */
    /* Debug("Focus Realized: [%d]", c ? c->win : 0); */
    return c;
}

void __HOT__
grabbuttons(Client *c, uint8_t focused)
{
    WMKeybindGrabButtons(c, focused);
}

void
grabkeys(void)
{
    WMKeybindGrabKeys();
}

/* DONOT USE */
void
iconify(Client *c)
{
    if(ISMAPICONIC(c))
    {   return;
    }

    const bool wassel = ISSELECTED(c);

    setwtypemapiconic(c, 1);
    sethidden(c, 1);

    setclientstate(c, XCB_WINDOW_ICONIC_STATE);

    abort();

    XCBUnmapWindow(_wm.dpy, c->win);

    if(wassel)
    {   focus(NULL);
    }
}

void
killclient(Client *c, enum KillType type)
{
    if(HASWMSAVEYOURSELF(c))
    {   sendprotocolevent(c, wmatom[WMSaveYourself]);
    }

    if(HASWMDELETEWINDOW(c) && type == Graceful)
    {   sendprotocolevent(c, wmatom[WMDeleteWindow]);
    }
    else
    {
        XCBWindow win = c->win;

        switch(type)
        {
            case Graceful:
                XCBKillClient(_wm.dpy, win);
                break;
            case Safedestroy:
                /* TODO */
                XCBKillClient(_wm.dpy, win);
                break;
            case Destroy:
                XCBDestroyWindow(_wm.dpy, win);
                break;
            default:
                XCBKillClient(_wm.dpy, win);
                break;
        }
    }
}

Client *
lastclient(Desktop *desk)
{
    return desk->clast;
}

Client *
lastfocus(Desktop *desk)
{
    return desk->flast;
}

Client *
laststack(Desktop *desk)
{
    return desk->slast;
}

void
managecleanup(void *replies[ManageClientLAST])
{
    /* Remove *_reply from structures
     * 'Wipe'
     */
    if(replies[ManageClientClass])
    {   XCBWipeGetWMClass(replies[ManageClientClass]);
    }
    if(replies[ManageClientWMProtocol])
    {   XCBWipeGetWMProtocols(replies[ManageClientWMProtocol]);
    }

    i32 i;
    for(i = 0; i < ManageClientLAST; ++i)
    {   free(replies[i]);
    }
}

void
managerequest(XCBWindow win, XCBCookie requests[ManageClientLAST])
{
    requests[ManageClientAttributes] = XCBGetWindowAttributesCookie(_wm.dpy, win);
    requests[ManageClientGeometry] = XCBGetWindowGeometryCookie(_wm.dpy, win);
    requests[ManageClientTransient] = PropGetTransientCookie(_wm.dpy, win);
    requests[ManageClientWType] = PropGetWindowTypeCookie(_wm.dpy, win);
    requests[ManageClientWState] = PropGetWindowStateCookie(_wm.dpy, win);
    requests[ManageClientSizeHint] = PropGetSizeHintsCookie(_wm.dpy, win);
    requests[ManageClientWMHints] = PropGetWMHintsCookie(_wm.dpy, win);
    requests[ManageClientWMState] = PropGetWMStateCookie(_wm.dpy, win);
    requests[ManageClientClass] = PropGetWMClassCookie(_wm.dpy, win);
    requests[ManageClientWMProtocol] = PropGetWMProtocolCookie(_wm.dpy, win);
    requests[ManageClientStrut] = PropGetStrutCookie(_wm.dpy, win);
    requests[ManageClientStrutP] = PropGetStrutpCookie(_wm.dpy, win);
    requests[ManageClientNetWMName] = PropGetNetWMNameCookie(_wm.dpy, win);
    requests[ManageClientWMName] = PropGetWMNameCookie(_wm.dpy, win);
    requests[ManageClientPid] = PropGetPidCookie(_wm.dpy, win);
    requests[ManageClientIcon] = PropGetIconCookie(_wm.dpy, win);
    requests[ManageClientMotif] = PropGetMotifHintsCookie(_wm.dpy, win);
    requests[ManageClientNetWMDesktop] = XCBGetWindowPropertyCookie(_wm.dpy, win, netatom[NetWMDesktop], 0, 1, False, XCB_ATOM_CARDINAL);
}

void
managereplies(XCBCookie requests[ManageClientLAST], void *replies[ManageClientLAST])
{
    XCBWindowGeometry *wg;
    XCBGetWindowAttributes *waattributes;
    XCBWindowProperty *wtypeunused;
    XCBWindowProperty *stateunused;
    XCBSizeHints hints;
    u8 hintstatus = 0;
    XCBWMHints *wmh;
    XCBWMClass cls = { ._reply = NULL };
    u8 clsstatus = 0;
    XCBWMProtocols wmprotocols = { ._reply = NULL, .atoms_len = 0 };
    u8 wmprotocolsstatus = 0;
    XCBWindowProperty *strutpreply;
    XCBWindowProperty *strutreply;
    XCBWindowProperty *netwmnamereply;
    XCBWindowProperty *wmnamereply;
    XCBWindowProperty *iconreply;
    XCBWindowProperty *wastates;
    XCBWindowProperty *motifreply;
    XCBWindowProperty *netwmdesktopreply;
    pid_t pid = 0;
    XCBWindow trans;
    u8 transstatus;
    /* wait for replies */
    waattributes = XCBGetWindowAttributesReply(_wm.dpy, requests[ManageClientAttributes]);
    wg = XCBGetWindowGeometryReply(_wm.dpy, requests[ManageClientGeometry]);
    transstatus = XCBGetTransientForHintReply(_wm.dpy, requests[ManageClientTransient], &trans);
    wtypeunused = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientWType]);
    stateunused = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientWState]);
    hintstatus = XCBGetWMNormalHintsReply(_wm.dpy, requests[ManageClientSizeHint], &hints);
    wmh = XCBGetWMHintsReply(_wm.dpy, requests[ManageClientWMHints]);
    clsstatus = XCBGetWMClassReply(_wm.dpy, requests[ManageClientClass], &cls);
    wmprotocolsstatus = XCBGetWMProtocolsReply(_wm.dpy, requests[ManageClientWMProtocol], &wmprotocols);
    strutreply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientStrut]);
    strutpreply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientStrutP]);
    netwmnamereply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientNetWMName]);
    wmnamereply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientWMName]);
    iconreply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientIcon]);
    wastates = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientWMState]);
    motifreply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientMotif]);
    pid = XCBGetPidReply(_wm.dpy, requests[ManageClientPid]);
    netwmdesktopreply = XCBGetWindowPropertyReply(_wm.dpy, requests[ManageClientNetWMDesktop]);

    XCBWindow *transreply = NULL;
    XCBSizeHints *sizehintsreply = NULL;
    XCBWMClass *classreply = NULL;
    XCBWMProtocols *wmprotocolsreply = NULL;
    int32_t *pidreply = NULL;

    if(transstatus)
    {
        transreply = malloc(sizeof(XCBWindow ));
        if(transreply)
        {   *transreply = trans;
        }
    }
    if(hintstatus)
    {
        sizehintsreply = malloc(sizeof(XCBSizeHints ));
        if(sizehintsreply)
        {   *sizehintsreply = hints;
        }
    }
    if(clsstatus)
    {
        classreply = malloc(sizeof(XCBWMClass ));
        if(classreply)
        {   *classreply = cls;
        }
        else
        {   XCBWipeGetWMClass(&cls);
        }
    }
    if(wmprotocolsstatus)
    {
        wmprotocolsreply = malloc(sizeof(XCBWMProtocols ));
        if(wmprotocolsreply)
        {   *wmprotocolsreply = wmprotocols;
        }
        else
        {   XCBWipeGetWMProtocols(&wmprotocols);
        }
    }

    const int PID_FAILURE = -1;
    if(pid != PID_FAILURE)
    {
        pidreply = malloc(sizeof(pid_t ));
        if(pidreply)
        {   *pidreply = pid;
        }
    }

    replies[ManageClientAttributes] = waattributes;
    replies[ManageClientGeometry] = wg;
    replies[ManageClientTransient] = transreply;
    replies[ManageClientWType] = wtypeunused;
    replies[ManageClientWState] = stateunused;
    replies[ManageClientSizeHint] = sizehintsreply;
    replies[ManageClientWMHints] = wmh;
    replies[ManageClientClass] = classreply;
    replies[ManageClientWMProtocol] = wmprotocolsreply;
    replies[ManageClientStrut] = strutreply;
    replies[ManageClientStrutP] = strutpreply;
    replies[ManageClientNetWMName] = netwmnamereply;
    replies[ManageClientWMName] = wmnamereply;
    replies[ManageClientWMState] = wastates;
    replies[ManageClientPid] = pidreply;
    replies[ManageClientIcon] = iconreply;
    replies[ManageClientMotif] = motifreply;
    replies[ManageClientNetWMDesktop] = netwmdesktopreply;
}


Client *
manage(XCBWindow win, bool allow_unmapped_window, void *replies[ManageClientLAST])
{
    Monitor *m = NULL;
    Client *c = NULL;

    /* checks */
    if(IS_WM_WINDOW(win))
    {   goto FAILURE;
    }
    if(!SHOULDMANAGE(win))
    {
        Debug("Cannot manage(): [%u]", win);
        goto FAILURE;
    }

    const u16 bw = 0;
    const u32 bcol = 0;
    const u8 showdecor = USGetSetting(&_cfg, UseDecorations).data8[0];

    const u32 inputmask = XCB_EVENT_MASK_ENTER_WINDOW|XCB_EVENT_MASK_FOCUS_CHANGE|XCB_EVENT_MASK_PROPERTY_CHANGE|XCB_EVENT_MASK_STRUCTURE_NOTIFY;

    /* we do it here before, because we are waiting for replies and for more memory. */
    c = createclient();

    XCBWindowGeometry *wg = replies[ManageClientGeometry];
    XCBGetWindowAttributes *waattributes = replies[ManageClientAttributes];
    XCBWindowProperty *wtypeunused = replies[ManageClientWType];
    XCBWindowProperty *stateunused = replies[ManageClientWState];
    XCBSizeHints *hints = replies[ManageClientSizeHint];
    XCBWMHints *wmh = replies[ManageClientWMHints];
    XCBWMClass *cls = replies[ManageClientClass];
    XCBWMProtocols *wmprotocols = replies[ManageClientWMProtocol];
    XCBWindowProperty *strutpreply = replies[ManageClientStrutP];
    XCBWindowProperty *strutreply = replies[ManageClientStrut];
    XCBWindowProperty *netwmnamereply = replies[ManageClientNetWMName];
    XCBWindowProperty *wmnamereply = replies[ManageClientWMName];
    XCBWindowProperty *iconreply = replies[ManageClientIcon];
    XCBWindowProperty *wastatereply = replies[ManageClientWMState];
    pid_t *pid = replies[ManageClientPid];
    XCBWindowProperty *motifreply = replies[ManageClientMotif];
    XCBWindowProperty *netwmdesktopreply = replies[ManageClientNetWMDesktop];
    XCBWindow *trans = replies[ManageClientTransient];

    u32 sizehints = 0;

    if(!CANMANAGE(win, allow_unmapped_window, waattributes, wastatereply))
    {   goto FAILURE;
    }

    if(!c)
    {   goto FAILURE;
    }

    c->win = win;

    if(strutpreply)
    {   updatestrutp(c, strutpreply);
    }
    else if(strutreply)
    {   updatestrut(c, strutreply);
    }

    /* this sets up the desktop which is quite important for some operations */
    clientinitcolormap(c, waattributes);
    clientinitgeom(c, wg);
    clientinitmon(c, allow_unmapped_window);
    clientinittrans(c, trans ? *trans : 0);
    clientinitwtype(c, wtypeunused);
    clientinitwstate(c, stateunused);
    clientinitnetwmdesktop(c, netwmdesktopreply);
    updatewindowprotocol(c, wmprotocols);
    setfloating(c, !!trans);
    /* Custom stuff */
    setclientpid(c, pid ? *pid : 0);
    setborderwidth(c, bw);
    setbordercolor32(c, bcol);
    updatetitle(c, getnamefromreply(netwmnamereply), getnamefromreply(wmnamereply));
    updateborder(c);
    sizehints = clientinitsizehints(c, hints);
    updateclass(c, cls);
    clientinitwmhints(c, wmh);
    updatemotifhints(c, motifreply);
    updateicon(c, iconreply);
    updateallowedactions(c);
    /* check if should be floating after, all size hints and other things are set. */
    clientinitfloat(c, sizehints);
    clientinitpos(c, trans ? *trans : 0, sizehints);
    clientinitdecor(c, inputmask);
    clientinitmapstate(c, waattributes);
    setshowdecor(c, showdecor);
    XCBSelectInput(_wm.dpy, win, inputmask);
    grabbuttons(c, 0);

    (void)addclienthash(c, c->win);
    (void)addclienthash(c, c->decor->win);

    attach(c);
    attachstack(c);
    attachfocus(c);
    appendgfocus(c);

    updateclientlist(win, ClientListAdd);
    setwtypemapnormal(c, 1);
    setclientstate(c, XCB_WINDOW_NORMAL_STATE);

    /* propagates border_width, if size doesn't change */
    configure(c);

    /* if its a new bar we dont want to return it as the monitor now manages it */
    if(ISBAR(c))
    {   setupbar(m, c);
    }

    if(ISDESKTOP(c))
    {
        setborderwidth(c, 0);
        setdisableborder(c, 1);
        updateborderwidth(c);
        setskiptaskbar(c, 1);
        setskippager(c, 1);
    }

    updateclientdesktop(c);

    if(HASSTRUT(c))
    {   updatedesktopworkarea();
    }

    goto CLEANUP;
FAILURE:
    if(c)
    {   cleanupclient(c);
    }
    c = NULL;
CLEANUP:
    return c;
}

void
maximize(Client *c)
{
    maximizehorz(c);
    maximizevert(c);
    Debug("Maximized: %u", c->win);
}

void
maximizehorz(Client *c)
{
    const Monitor *m = c->desktop->mon;
    i32 x = m->wx;
    i32 y = c->y;
    i32 w = m->ww - (WIDTH(c) - c->w);
    i32 h = c->h;
    resize(c, x, y, w, h, 0);
}

void
maximizevert(Client *c)
{
    const Monitor *m = c->desktop->mon;
    i32 x = c->x;
    i32 y = m->wy;
    i32 w = c->w;
    i32 h = m->wh - (HEIGHT(c) - c->h);
    resize(c, x, y, w, h, 0);
}

Client *
nextclient(Client *c)
{
    return c ? c->next : c;
}

Client *
nextstack(Client *c)
{
    return c ? c->snext : c;
}

Client *
nextfocus(Client *c)
{
    return c ? c->fnext : c;
}

Client *
nexttiled(Client *c)
{
    for(; c && (ISFLOATING(c) || !CANFOCUS(c)); c = nextstack(c));
    return c;
}

Client *
nextvisible(Client *c)
{
    for(; c && !ISVISIBLE(c); c = c->next);
    return c;
}

Client *
prevclient(Client *c)
{
    return c ? c->prev : c;
}

Client *
prevfocus(Client *c)
{
    return c ? c->fprev : c;
}

Client *
prevstack(Client *c)
{
    return c ? c->sprev : c;
}


Client *
prevvisible(Client *c)
{
    for(; c && !ISVISIBLE(c); c = prevstack(c));

    return c;
}

void
resize(Client *c, i32 x, i32 y, i32 width, i32 height, uint8_t interact)
{
    /* Debug("(x: %d, y: %d), (w: %d, h: %d)", x, y, width, height); */
    if(applysizehints(c, &x, &y, &width, &height, interact))
    {   resizeclient(c, x, y, width, height);
    }
}

void
resizeclient(Client *c, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    u32 mask = 0;

    width = MAX(width, 1);
    height = MAX(height, 1);

    if(c->x != x)
    {
        c->oldx = c->x;
        c->x = x;
        mask |= XCB_CONFIG_WINDOW_X;
    }

    if(c->y != y)
    {
        c->oldy = c->y;
        c->y = y;
        mask |= XCB_CONFIG_WINDOW_Y;
    }

    if(c->w != width)
    {
        c->oldw = c->w;
        c->w = width;
        mask |= XCB_CONFIG_WINDOW_WIDTH;
    }

    if(c->h != height)
    {
        c->oldh = c->h;
        c->h = height;
        mask |= XCB_CONFIG_WINDOW_HEIGHT;
    }

    XCBWindowChanges changes =
    {
        .x = x,
        .y = y,
        .width = width,
        .height = height,
    };

    if(!mask)
    {
        Debug("[%u] No mask changes", c->win);
        return;
    }

    /* Process resize requests only to visible clients as to.
     * 1.) Save resources, no need to handle non visible windows.
     * 2.) Incase that the window does get visible make it not appear to be movable (different desktop).
     * 3.) Prevent the window from moving itself back into view, when it should be hidden.
     * 4.) Incase a window does want focus, we switch to that desktop respectively and let showhide() do the work.
     */
    if(ISVISIBLE(c))
    {
        if(ISDECORACTIVE(c))
        {   decorationupdate(c->decor, c);
        }
        else
        {   XCBConfigureWindow(_wm.dpy, c->win, mask, &changes);
        }
    }

    if(!ISDESKTOP(c))
    {
        setclientnetstate(c, netatom[NetWMStateMaximizedVert], !!ISMAXVERT(c));
        setclientnetstate(c, netatom[NetWMStateMaximizedHorz], !!ISMAXHORZ(c));
    }

    configure(c);
}

void
resizemove(Client *c, int16_t x, int16_t y, uint8_t interact)
{
    i32 _x = x;
    i32 _y = y;
    i32 width = c->w;
    i32 height = c->h;
    if(applysizehints(c, &_x, &_y, &width, &height, interact))
    {
        (void)width;
        (void)height;
        resizeclient(c, _x, _y, c->w, c->h);
    }
}

void
sendprotocolevent(Client *c, XCBAtom proto)
{
    XCBEvent ev = {0};
    XCBClientMessageEvent *cev = &ev.xclient;

    cev->type = wmatom[WMProtocols];
    cev->response_type = XCB_CLIENT_MESSAGE;
    cev->window = c->win;
    cev->format = 32;
    cev->data.data32[0] = proto;
    /* TODO WMTakeFocus should receive a real timestamp not XCB_CURRENT_TIME */
    cev->data.data32[1] = XCB_CURRENT_TIME;

    XCBSendEvent(_wm.dpy, c->win, False, XCBNoEventMask, (const char *)&ev);
}

void
setalwaysontop(Client *c, u8 state)
{
    SETFLAG(c->ewmhflags, WStateFlagAbove, !!state);
}

void
setalwaysonbottom(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagBelow, !!state);
}

void
setborderalpha(Client *c, uint8_t alpha)
{
    c->bcol &= ~((u32)UINT8_MAX << 24);
    c->bcol |= (u32)alpha << 24;
}

void
setbordercolor(Client *c, uint8_t red, uint8_t green, uint8_t blue)
{
    const u32 col = blue + (green << 8) + (red << 16);
    setbordercolor32(c, col);
}

void
setbordercolor32(Client *c, uint32_t col)
{
    const u32 mask = (UINT32_MAX ^ (((uint32_t)UINT8_MAX) << 24));
    c->bcol &= ~mask;
    c->bcol |= col & mask;
}

void
setborderwidth(Client *c, uint16_t border_width)
{
    if(!DISABLEBORDER(c))
    {
        c->oldbw = c->bw;
        c->bw = border_width;
    }
}

void
setclientdesktop(Client *c, Desktop *desk)
{
    if(c->desktop == desk)
    {
        DebugWarn("Client is already on desktop: [%d]?[%d]", c->win, desk->num);
        return;
    }

    if(ISFOCUSED(c))
    {   unfocus(c, 0);
    }

    detachcompletely(c);
    c->desktop = desk;
    attach(c);
    attachstack(c);
    attachfocus(c);

    updateclientdesktop(c);
}

void
setclientstate(Client *c, u8 state)
{
    /* Due to windows only having 1 map state we can set this without needing to replace other data */
    const i32 data[2] = { state, XCB_NONE };
    XCBChangeProperty(_wm.dpy, c->win, wmatom[WMState], wmatom[WMState], 32, XCBPropModeReplace, (unsigned char *)data, 2);
}

void
setclientwtype(Client *c, XCBAtom atom, u8 state)
{
    PropArg arg;
    arg.ui[0] = atom;
    if(state)
    {   PropListenArg(_wm.dpy, c->win, PropSetWtype, arg);
    }
    else
    {   PropListenArg(_wm.dpy, c->win, PropUnsetWtype, arg);
    }
}

void
setclientnetstate(Client *c, XCBAtom atom, u8 state)
{
    PropArg arg;
    arg.ui[0] = atom;
    if(state)
    {   PropListenArg(_wm.dpy, c->win, PropSetWState, arg);
    }
    else
    {   PropListenArg(_wm.dpy, c->win, PropUnsetWState, arg);
    }
}

void
setdisableborder(Client *c, uint8_t state)
{
    SETFLAG(c->flags, ClientFlagDisableBorder, !!state);
}

void
setclientpid(Client *c, pid_t pid)
{
    c->pid = pid;
}

void
setmapstate(Client *c, enum WMMapState state)
{
    switch(state)
    {
        default:
        case WMMapStateMapped:
            SETFLAG(c->flags, ClientFlagMapped, 1);
            break;
        case WMMapStateUnmapped:
            SETFLAG(c->flags, ClientFlagMapped, 0);
            break;
    }
}

void
setwtypedesktop(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagDesktop, !!state);
}

void
setwtypedialog(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagDialog, !!state);
}

void
setwtypedock(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagDock, !!state);
}

void
setwtypetoolbar(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagToolbar, !!state);
}

void
setwtypemenu(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagMenu, !!state);
}

void
setwtypeneverfocus(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagNeverFocus, !!state);
}

void
setwtypeutility(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagUtility, !!state);
}

void
setwtypesplash(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagSplash, !!state);
}

void
setwtypedropdownmenu(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagDropdownMenu, !!state);
}

void
setwtypepopupmenu(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagPopupMenu, !!state);
}

void
setwtypetooltip(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagTooltip, !!state);
}

void
setwtypenotification(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagNotification, !!state);
}

void
setwtypecombo(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagCombo, !!state);
}

void
setwtypednd(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagDnd, !!state);
}

void
setwtypenormal(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WTypeFlagNormal, !!state);
}

void
setwtypemapiconic(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagMapIconic, !!state);
}

void
setwtypemapnormal(Client *c, uint8_t state)
{
    setwtypemapiconic(c, !state);
}

void
setwmtakefocus(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagWMTakeFocus, !!state);
}

void
setwmsaveyourself(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagWMSaveYourself, !!state);
}

void
setwmdeletewindow(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagWMDeleteWindow, !!state);
}

void
setskippager(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagSkipPager, !!state);
}

void
setskiptaskbar(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagSkipTaskbar, !!state);
}

void
setshowdecor(Client *c, uint8_t state)
{
    if(state)
    {   DebugWarn("decorations are disabled in this version of vox-wm due to compatibilityissues");
    }

    state = 0;
    enum __FrameExtents
    {
        __FrameExtentsLW,   /* Left "decoration" Width */
        __FrameExtentsRW,   /* Right "decoration" Width */
        __FrameExtentsTW,   /* Top "decoration" Width, AKA the Height */
        __FrameExtentsBW,   /* Bottom "decoration" Width, AKA the Height */
    };

    u32 data[4] = { 0, 0, 0, 0 };

    if(state)
    {   decorationhold(c->decor, c);
    }
    else
    {   decorationrelease(c->decor, c);
    }

    SETFLAG(c->flags, ClientFlagShowDecor, !!state);

    XCBChangeProperty(_wm.dpy, c->win, netatom[NetWMFrameExtents], XCB_ATOM_CARDINAL, 32, XCBPropModeReplace, (unsigned char *)data, 4);
}

void
setfullscreen(Client *c, u8 state)
{
    if(state && !ISFULLSCREEN(c))
    {
        setclientnetstate(c, netatom[NetWMStateFullscreen], 1);
        setborderwidth(c, c->bw);
        setborderwidth(c, 0);
    }
    else if(!state && ISFULLSCREEN(c))
    {
        setclientnetstate(c, netatom[NetWMStateFullscreen], 0);
        setborderwidth(c, c->oldbw);
    }
    updateborderwidth(c);
    SETFLAG(c->ewmhflags, WStateFlagFullscreen, !!state);
}

void
setfloating(Client *c, uint8_t state)
{
    SETFLAG(c->flags, ClientFlagWasFloating, !!(c->flags & ClientFlagFloating));
    SETFLAG(c->flags, ClientFlagFloating, !!state);
}

void
setfocus(Client *c)
{
    if(!ISMAPPED(c))
    {
        Debug0("unmapped windows cannot set their focus....");
        return;
    }

    if(NEVERHOLDFOCUS(c))
    {   return;
    }

    if(HASWMTAKEFOCUS(c))
    {   sendprotocolevent(c, wmatom[WMTakeFocus]);
    }

    /* ICCCM SAYS that
     *
     * NEVERFOCUS HASWMTAKEFOCUS <- never focus directly
     * !NEVERFOCUS !HASWMTAKEFOCUS <- focus directly
     * !NEVERFOCUS HASWMTAKEFOCUS <- both
     */
    if(!NEVERFOCUS(c))
    {   XCBSetInputFocus(_wm.dpy, c->win, XCB_INPUT_FOCUS_POINTER_ROOT, XCB_CURRENT_TIME);
    }

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetActiveWindow], XCB_ATOM_WINDOW, 32, XCBPropModeReplace, &c->win, 1);
    setclientnetstate(c, netatom[NetWMStateFocused], 1);
    SETFLAG(c->ewmhflags, WStateFlagFocused, 1);
}

void
sethidden(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagHidden, !!state);
}

void
setkeepfocus(Client *c, uint8_t state)
{
    SETFLAG(c->flags, ClientFlagKeepFocus, !!state);
}

void
setmaximizedvert(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagMaximizedVert, !!state);
}

void
setmaximizedhorz(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagMaximizedHorz, !!state);
}

void
setshaded(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagShaded, !!state);
}

void
setmodal(Client *c, uint8_t state)
{
    SETFLAG(c->ewmhflags, WStateFlagModal, !!state);
}

void
setoverrideredirect(Client *c, uint8_t state)
{
    SETFLAG(c->flags, ClientFlagOverrideRedirect, !!state);
}

/* TODO TEHCNICALY this is wrong since _NET_WM_STATE_STICKY and WMSticky are 2 diff flags */
void
setsticky(Client *c, u8 state)
{
    if(ISDESKTOP(c) || ISBAR(c))
    {   state = 1;
    }

    SETFLAG(c->ewmhflags, WStateFlagSticky, !!state);
}

void
seturgent(Client *c, uint8_t state)
{
    XCBCookie wmhcookie = XCBGetWMHintsCookie(_wm.dpy, c->win);
    XCBWMHints *wmh = XCBGetWMHintsReply(_wm.dpy, wmhcookie);
    SETFLAG(c->ewmhflags, WStateFlagDemandAttention, !!state);

    if(state)
    {   /* set window border */
    }
    else
    {   /* set window border */
    }

    if(wmh)
    {
        wmh->flags = state ? (wmh->flags | XCB_WM_HINT_URGENCY) : (wmh->flags & ~XCB_WM_HINT_URGENCY);
        XCBSetWMHintsCookie(_wm.dpy, c->win, wmh);
        free(wmh);
    }
    /* drawbar */
}

static void
hidecoords(Client *c, Cardinal side, i32 *x, i32 *y)
{
    enum { DX, DY, D_LAST };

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

    i32 minx = INT32_MAX;
    i32 miny = INT32_MAX;
    i32 maxx = INT32_MIN;
    i32 maxy = INT32_MIN;

    for(Monitor *m = _wm.mons; m; m = nextmonitor(m))
    {
        minx = MIN(minx, m->mx);
        miny = MIN(miny, m->my);

        maxx = MAX(maxx, m->mx + m->mw);
        maxy = MAX(maxy, m->my + m->mh);
    }

    const double vx = key[side][DX];
    const double vy = key[side][DY];

    const double w = WIDTH(c);
    const double h = HEIGHT(c);

    /* How far we need to travel  */
    double t = 0.0;

    if(vx < 0.0)
    {
        double d = ((double)c->x + w - minx) / -vx;

        t = MAX(t, d);
    }
    else if(vx > 0.0)
    {
        double d = ((double)maxx - c->x) / vx;

        t = MAX(t, d);
    }

    if(vy < 0.0)
    {
        double d = ((double)c->y + h - miny) / -vy;

        t = MAX(t, d);
    }
    else if(vy > 0.0)
    {
        double d = ((double)maxy - c->y) / vy;

        t = MAX(t, d);
    }

    /*
     * Small extra margin so the border/shadow/compositor doesn't
     * leave a pixel hanging around.
     */
    t += 32.0;

    *x = (i32)(c->x + vx * t);
    *y = (i32)(c->y + vy * t);
}

void
showhide(Client *c)
{
    i32 x;
    i32 y;
    Monitor *m = c->desktop->mon;

    x = c->x;
    y = c->y;

    if(!ISVISIBLE(c))
    {
        Cardinal side = North;

        if(!ISBAR(c))
        {
            side = dirtoemptymonl(m);

            /* default to moving up */
            if(side == CardinalCount && moncount() > 1)
            {
                side = North;
                Debug0("No empty monitor found.");
            }
            else
            {
                /* scroll left */
                if(!dirtomon(m, West) && !dirtomon(m, East))
                {   side = East;
                }
                /* scroll north */
                else if(!dirtomon(m, North) && !dirtomon(m, South))
                {   side = South;
                }
            }
        }
        else
        {
            /* bars have special privelages */
            enum BarSides bside = GETBARSIDE(m, c, 0);

            switch(bside)
            {
                case BarSideTop:    side = North; break;
                case BarSideBottom: side = South; break;
                case BarSideLeft:   side = West;  break;
                case BarSideRight:  side = East;  break;
                default:            side = North; break;
            }
        }

        if(side < 0 || side >= CardinalCount)
        {
            Debug("Invalid side: %d", side);
            side = North;
        }

        hidecoords(c, side, &x, &y);
    }

    /* Hidden clients may have changed their size off screen */
    if(ISVISIBLE(c))
    {   XCBMoveResizeWindow(_wm.dpy, c->win, x, y, c->w, c->h);
    }
    else
    {   XCBMoveWindow(_wm.dpy, c->win, x, y);
    }
}

Client *
startclient(Desktop *desk)
{
    return desk->clients;
}

Client *
startfocus(Desktop *desk)
{
    return desk->focus;
}

Client *
startstack(Desktop *desk)
{
    return desk->stack;
}

void
unfocus(Client *c, uint8_t setfocus)
{
    if(c)
    {
        grabbuttons(c, 0);
        updatebordercol(c);
        setclientnetstate(c, netatom[NetWMStateFocused], 0);
    }

    if(setfocus)
    {
        XCBWindow noactivewindow = XCB_NONE;

        XCBSetInputFocus(_wm.dpy, _wm.root, XCB_INPUT_FOCUS_POINTER_ROOT, XCB_CURRENT_TIME);
        XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetActiveWindow], XCB_ATOM_WINDOW, 32, XCBPropModeReplace, &noactivewindow, 1);
    }

    if(c)
    {   SETFLAG(c->ewmhflags, WStateFlagFocused, 0);
    }
}

void
updateicon(Client *c, XCBWindowProperty *iconprop)
{
    free(c->icon);
    c->icon = geticonprop(iconprop);
}

void
updateborder(Client *c)
{
    updateborderwidth(c);
    updatebordercol(c);
}

void
updatebordercol(Client *c)
{
    XCBWindow win;

    if(ISDECORACTIVE(c))
    {   win = c->decor->win;
    }
    else
    {   win = c->win;
    }

    XCBSetWindowBorder(_wm.dpy, win, c->bcol);
}

void
updateborderwidth(Client *c)
{
    XCBWindow win;

    if(ISDECORACTIVE(c))
    {   win = c->decor->win;
    }
    else
    {   win = c->win;
    }

    XCBSetWindowBorderWidth(_wm.dpy, win, c->bw);
}

void
updateclientdesktop(Client *c)
{
    u32 deskindex;

    if(ISSTICKY(c))
    {   deskindex = UINT32_MAX;
    }
    else if(c->desktop)
    {   deskindex = c->desktop->num;
    }
    else
    {
        Debug("Attempted to call updateclientdesktop of unattached client, on: [%d]", c->win);
    }

    XCBChangeProperty(_wm.dpy, c->win, netatom[NetWMDesktop], XCB_ATOM_CARDINAL, 32, XCBPropModeReplace, &deskindex, 1);
}

void
unmanage(Client *c, uint8_t destroyed)
{
    const XCBWindow win = c->win;
    const u32 hadstrut = HASSTRUT(c);
    const bool wasfocused = ISFOCUSED(c) && c->desktop == _wm.selmon->desksel;

    /* prevent dangling pointer here woops */
    if(!destroyed)
    {
        XERROR_ADD_SKIP_ID(c->win);

        XCBUngrabButton(_wm.dpy, XCBButtonAny, XCBModMaskAny, c->win);

        if(c->decor && c->decor->win != XCBNone)
        {   XCBUngrabButton(_wm.dpy, XCBButtonAny, XCBModMaskAny, c->decor->win);
        }

        decorationrelease(c->decor, c);
        setclientstate(c, XCB_WINDOW_WITHDRAWN_STATE);

        XCBDeleteProperty(_wm.dpy, c->win, netatom[NetWMDesktop]);
        XCBDeleteProperty(_wm.dpy, c->win, netatom[NetWMState]);
        XCBDeleteProperty(_wm.dpy, c->win, netatom[NetWMAllowedActions]);

        XCBRemoveFromSaveSet(_wm.dpy, c->win);

    }

    REMOVECLIENTREFERENCES(c);

    if(hadstrut)
    {   updatedesktopworkarea();
    }

    /* Destroy colormap */
    updatecolormap(c, 0);
    updateclientlist(win, ClientListRemove);
    cleanupclient(c);

    /* TODO dialog may have focused child already */
    if(wasfocused)
    {   focus(NULL);
    }

    Debug("Unmanaged: [%u]", win);
}

void
unmaximize(Client *c)
{
    unmaximizevert(c);
    unmaximizehorz(c);
    Debug("Umaximized: [%u]", c->win);
}

void
unmaximizehorz(Client *c)
{
    i32 x = c->oldx;
    i32 y = c->y;
    i32 w = c->oldw;
    i32 h = c->h;

    if(DOCKEDHORZ(c))
    {
        /* if never maximized */
        if(WASDOCKEDHORZ(c))
        {   resize(c, x / 2, y, w / 2, h, 0);
        }
        else
        {   resize(c, x, y, w, h, 0);
        }
    }
    else
    {   Debug("Client already unmaxed horz: [%u]", c->win);
    }
}

void
unmaximizevert(Client *c)
{
    i32 x = c->x;
    i32 y = c->oldy;
    i32 w = c->w;
    i32 h = c->oldh;

    if(DOCKEDVERT(c))
    {
        if(WASDOCKEDVERT(c))
        {   resize(c, x, y / 2, w, h / 2, 0);
        }
        else
        {   resize(c, x, y, w, h, 0);
        }
    }
    else
    {   Debug("Client already unmaxed vert: [%u]", c->win);
    }
}

void
updateallowedactions(Client *c)
{
    enum { MOVE, CHANGE_DESKTOP, CLOSE, ABOVE, BELOW, FULLSCREEN, RESIZE, MAXHORZ, MAXVERT, SHADE, STICK, ACTIONS_LAST };

    XCBAtom actions[ACTIONS_LAST];
    i32 len = 0;

    if(!ISDESKTOP(c))
    {
        bool fixedw = c->minw && c->minw == c->maxw;
        bool fixedh = c->minh && c->minh == c->maxh;

        actions[len++] = netatom[NetWMActionMove];
        actions[len++] = netatom[NetWMActionChangeDesktop];
        actions[len++] = netatom[NetWMActionClose];
        actions[len++] = netatom[NetWMActionAbove];
        actions[len++] = netatom[NetWMActionBelow];
        actions[len++] = netatom[NetWMActionFullscreen];
        actions[len++] = netatom[NetWMActionShade];
        actions[len++] = netatom[NetWMActionStick];

        /* TODO ad FIXEDW and FIXEDH */
        if(!ISFIXED(c))
        {   actions[len++] = netatom[NetWMActionResize];
        }

        if(!fixedw)
        {   actions[len++] = netatom[NetWMActionMaximizeHorz];
        }

        if(!fixedh)
        {   actions[len++] = netatom[NetWMActionMaximizeVert];
        }
    }

    XCBChangeProperty(_wm.dpy, c->win, netatom[NetWMAllowedActions], XCB_ATOM_ATOM, 32, XCBPropModeReplace, actions, len);
}

void
updateclass(Client *c, XCBWMClass *_class)
{
    const u32 MAX_LEN = 1024;
    if(_class)
    {
        if(_class->class_name)
        {
            const u32 CLASS_NAME_LEN = strnlen(_class->class_name, MAX_LEN) + 1;
            const size_t CLASS_NAME_SIZE = sizeof(char) * CLASS_NAME_LEN;
            char *clsname = malloc(CLASS_NAME_SIZE);
            if(clsname)
            {
                memcpy(clsname, _class->class_name, CLASS_NAME_SIZE - sizeof(char));
                clsname[CLASS_NAME_LEN - 1] = '\0';
                free(c->classname);
                c->classname = clsname;
            }
        }
        if(_class->instance_name)
        {
            const u32 INSTANCE_NAME_LEN = strnlen(_class->instance_name, MAX_LEN) + 1;
            const size_t INSTANCE_NAME_SIZE = sizeof(char) * INSTANCE_NAME_LEN;
            char *iname = malloc(INSTANCE_NAME_SIZE);
            if(iname)
            {
                memcpy(iname, _class->instance_name, INSTANCE_NAME_SIZE - sizeof(char));
                iname[INSTANCE_NAME_LEN - 1] = '\0';
                free(c->instancename);
                c->instancename = iname;
            }
        }
    }
}

void
updatecolormap(Client *c, XCBColormap colormap)
{
    if(c->colormap)
    {   XCBUninstallColormap(_wm.dpy, c->colormap);
    }
    if(colormap)
    {   XCBInstallColormap(_wm.dpy, colormap);
    }
    c->colormap = colormap;
}

static void
__update_motif_decor(Client *c, uint32_t hints)
{
    /* bit definitions for MwmHints.decorations */
    const u32 DECOR_ALL = 1 << 0;
    const u32 DECOR_BORDER = 1 << 1;
    const u32 DECOR_RESIZEH = 1 << 2;
    const u32 DECOR_TITLE = 1 << 3;
    const u32 DECOR_MENU = 1 << 4;
    const u32 DECOR_MINIMIZE = 1 << 5;
    const u32 DECOR_MAXIMIZE = 1 << 6;

    if(hints & DECOR_ALL)
    {   hints |= (uint32_t)~0;
    }

    if(hints & DECOR_BORDER)
    {
        setborderwidth(c, c->oldbw);
        updateborderwidth(c);
    }
    else
    {
        setdisableborder(c, 0);
        setborderwidth(c, 0);
        updateborderwidth(c);
        setdisableborder(c, 1);
    }
    if(hints & DECOR_RESIZEH)
    {
        (void)hints;
    }

    if(hints & DECOR_TITLE)
    {   (void)hints;
    }
    else
    {   (void)hints;
    }

    if(hints & DECOR_MENU)
    {   (void)hints;
    }
    if(hints & DECOR_MINIMIZE || hints & DECOR_MAXIMIZE)
    {   (void)hints;
    }
}

static void __update_motif_func(Client *c, int32_t hints)
{
    /* bit definitions for MwmHints.functions */
    const u32 FUNCS_ALL = 1 << 0;
    const u32 FUNCS_RESIZE = 1 << 1;
    const u32 FUNCS_MOVE = 1 << 2;
    const u32 FUNCS_MINIMIZE = 1 << 3;
    const u32 FUNCS_MAXIMIZE = 1 << 4;
    const u32 FUNCS_CLOSE = 1 << 5;

    if(hints & FUNCS_ALL)
    {   hints |= (int32_t)~0;
    }

    if(hints & FUNCS_RESIZE)
    {   /* NOP */
    }
    else
    {   /* IDK set fixed or something */
    }
    if(hints & FUNCS_MOVE)
    {   /* IGNORE */
    }
    if(hints & FUNCS_MINIMIZE)
    {   /* IGNORE */
    }
    if(hints & FUNCS_MAXIMIZE)
    {   /* IGNORE */
    }
    if(hints & FUNCS_CLOSE)
    {   /* IGNORE */
    }
}

static void __update_motif_input(Client *c, int32_t hints)
{
    /* values for MwmHints.input_mode */
    enum ___input
    {
        INPUT_MODELESS = 0,
        INPUT_PRIMARY_MODAL = 1,
        INPUT_SYSTEM_MODAL = 2,
        INPUT_FULL_MODAL = 3,
    };

    switch(hints)
    {
        case INPUT_PRIMARY_MODAL:
        case INPUT_SYSTEM_MODAL:
        case INPUT_FULL_MODAL:
            /* FALLTHROUGH */
            /* TODO: Add a hash to client "class" name attribute and just make it so 1 primary window is allowed
             * AKA just HASH the primary class name to be urgent/active window
             */
            seturgent(c, 1);
            break;

        case INPUT_MODELESS:
            /* FALLTHROUGH */
        default:
            break;
    }
}

static void __update_motif_status(Client *c, int32_t hints)
{
    /* bit definitions for MwmHints.status */
    const u32 STATUS_TEAROFF_WIDOW = 1 << 0;
    if(hints & STATUS_TEAROFF_WIDOW)
    {   setmodal(c, 1);
    }
}


void
updatemotifhints(Client *c, XCBWindowProperty *motifprop)
{
    /* bit definitions for MwmHints.flags */
    const u32 HINTS_FUNCTIONS = 1 << 0;
    const u32 HINTS_DECORATION = 1 << 1;
    const u32 HINTS_INPUT_MODE = 1 << 2;
    const u32 HINTS_STATUS = 1 << 3;

    if(motifprop)
    {
        MotifWmHints *hints = XCBGetPropertyValue(motifprop);
        uint32_t len = 0;
        XCBGetPropertyValueLength(motifprop, sizeof(MotifWmHints), &len);
        if(hints && len == 1)
        {
            if(hints->flags & HINTS_DECORATION)
            {   __update_motif_decor(c, hints->decorations);
            }
            if(hints->flags & HINTS_FUNCTIONS)
            {   __update_motif_func(c, hints->functions);
            }
            if(hints->flags & HINTS_INPUT_MODE)
            {   __update_motif_input(c, hints->input_mode);
            }
            if(hints->flags & HINTS_STATUS)
            {   __update_motif_status(c, hints->status);
            }
        }
    }
}

void
updatesizehints(Client *c, XCBSizeHints *size)
{
    if(!size)
    {   return;
    }

    /* https://xorg.freedesktop.org/archive/X11R6.7.0/PDF/icccm.pdf */
    /*
     * min_width INT32 If missing, assume base_width
     * min_height INT32 If missing, assume base_height
     * max_width INT32
     * max_height INT32
     * width_inc INT32
     * height_inc INT32
     * min_aspect (INT32,INT32)
     * max_aspect (INT32,INT32)
     * base_width INT32 If missing, assume min_width
     * base_height INT32 If missing, assume min_height
     * win_gravity INT32 If missing, assume NorthWest
     */
    i32 basew = 0;
    i32 baseh = 0;
    i32 minw = 0;
    i32 minh = 0;
    i32 maxw = 0;
    i32 maxh = 0;
    i32 incw = 0;
    i32 inch = 0;
    float mina = 0.0f;
    float maxa = 0.0f;
    i32 gravity = XCBNorthWestGravity;

    if(size->flags & XCB_SIZE_HINT_P_MIN_SIZE)
    {
        minw = size->min_width;
        minh = size->min_height;
    }
    else if(size->flags & XCB_SIZE_HINT_P_BASE_SIZE)
    {
        minw = size->base_width;
        minh = size->base_height;
    }

    if(size->flags & XCB_SIZE_HINT_P_BASE_SIZE)
    {
        basew = size->base_width;
        baseh = size->base_height;
    }
    else if(size->flags & XCB_SIZE_HINT_P_MIN_SIZE)
    {
        basew = size->min_width;
        baseh = size->min_height;
    }

    if(size->flags & XCB_SIZE_HINT_P_RESIZE_INC)
    {
        incw = size->width_inc;
        inch = size->height_inc;
    }
    if(size->flags & XCB_SIZE_HINT_P_MAX_SIZE)
    {
        maxw = size->max_width;
        maxh = size->max_height;
    }

    if(size->flags & XCB_SIZE_HINT_P_ASPECT)
    {
        if(size->min_aspect_num == 0)
        {   size->min_aspect_num = 1;
        }

        if(size->max_aspect_den == 0)
        {   size->max_aspect_den = 1;
        }

        mina = (float)size->min_aspect_den / size->min_aspect_num;
        maxa = (float)size->max_aspect_num / size->max_aspect_den;
        mina = fabsf(mina);
        maxa = fabsf(maxa);
    }

    if(size->flags & XCB_SIZE_HINT_P_WIN_GRAVITY)
    {   gravity = size->win_gravity;
    }

    /* clamp */
    minw = MIN(minw, UINT16_MAX);
    minh = MIN(minh, UINT16_MAX);
    maxw = MIN(maxw, UINT16_MAX);
    maxh = MIN(maxh, UINT16_MAX);
    basew = MIN(basew, UINT16_MAX);
    baseh = MIN(baseh, UINT16_MAX);
    (void)mina;
    (void)maxa;
    inch = MIN(inch, UINT16_MAX);
    incw = MIN(incw, UINT16_MAX);
    gravity = MIN(gravity, XCBStaticGravity);

    /* cleanse impossible sizes */
    minw = MAX(minw, 0);
    minh = MAX(minh, 0);
    maxw = MAX(maxw, 0);
    maxh = MAX(maxh, 0);
    basew = MAX(basew, 0);
    baseh = MAX(baseh, 0);
    mina = MAX(mina, 0);
    maxa = MAX(maxa, 0);
    inch = MAX(inch, 0);
    incw = MAX(incw, 0);
    gravity = MAX(gravity, 0);

    c->minw = minw;
    c->minh = minh;
    c->maxw = maxw;
    c->maxh = maxh;
    c->basew = basew;
    c->baseh = baseh;
    c->mina = mina;
    c->maxa = maxa;
    c->inch = inch;
    c->incw = incw;
    c->gravity = gravity;

    updateallowedactions(c);
}

void
updatestrut(Client *c, XCBWindowProperty *strutprop)
{
    if(!strutprop)
    {   return;
    }

    const size_t UNIT_SIZE = sizeof(uint32_t);
    const size_t LEN_SIZE = 4;
    uint32_t len = 0;

    int status;

    /* ignore, X said that this property does not exist on the window but it succceds with response_type = 1, if this were a error rpesonse tpy would be 0, I think */
    if(strutprop->format == 0 && strutprop->length == 0 && strutprop->response_type == 1)
    {   return;
    }

    if(strutprop->type != XCB_ATOM_CARDINAL || strutprop->format != 32)
    {
        DebugWarn("WindowProperty Value has wrong format");
        return;
    }

    status = XCBGetWindowPropertyValueLength(strutprop, UNIT_SIZE, &len);

    if(status)
    {
        DebugWarn("WindowProperty Value has no length");
        return;
    }

    if(len != LEN_SIZE)
    {
        DebugWarn("WindowProperty Value has wrong length");
        return;
    }

    void *data = XCBGetWindowPropertyValue(strutprop);

    if(!data)
    {
        DebugWarn("WindowProperty Value has no data");
        return;
    }

    uint32_t *dataclean = data;

    uint32_t left = dataclean[0];
    uint32_t right = dataclean[1];
    uint32_t top = dataclean[2];
    uint32_t bottom = dataclean[3];

    int i;

    for(i = 0; i < WMStrutDirectionLAST; ++i)
    {   c->strutstart[i] = 0;
    }

    c->strutend[WMStrutDirectionLeft] = MAX(_wm.sw - 1, 0);
    c->strutend[WMStrutDirectionRight] = MAX(_wm.sw - 1, 0);
    c->strutend[WMStrutDirectionTop] = MAX(_wm.sh - 1, 0);
    c->strutend[WMStrutDirectionBottom] = MAX(_wm.sh - 1, 0);

    c->strutdepth[WMStrutDirectionLeft] = MIN(left, UINT16_MAX);
    c->strutdepth[WMStrutDirectionRight] = MIN(right, UINT16_MAX);
    c->strutdepth[WMStrutDirectionTop] = MIN(top, UINT16_MAX);
    c->strutdepth[WMStrutDirectionBottom] = MIN(bottom, UINT16_MAX);
}

void
updatestrutp(Client *c, XCBWindowProperty *strutpprop)
{
    if(!strutpprop)
    {   return;
    }

    /* strut normal */
    const size_t UNIT_SIZE = sizeof(uint32_t);
    const size_t LEN_SIZE = 12;
    uint32_t len = 0;

    int status;

    /* ignore, X said that this property does not exist on the window but it succceds with response_type = 1, if this were a error rpesonse tpy would be 0, I think */
    if(strutpprop->format == 0 && strutpprop->length == 0 && strutpprop->response_type == 1)
    {   return;
    }

    if(strutpprop->type != XCB_ATOM_CARDINAL || strutpprop->format != 32)
    {
        DebugWarn("WindowProperty Value has wrong format");
        return;
    }

    status = XCBGetWindowPropertyValueLength(strutpprop, UNIT_SIZE, &len);

    if(status)
    {
        DebugWarn("WindowProperty Value has no length");
        return;
    }

    if(len != LEN_SIZE)
    {
        DebugWarn("WindowProperty Value has wrong length");
        return;
    }

    void *data = XCBGetWindowPropertyValue(strutpprop);

    if(!data)
    {
        DebugWarn("WindowProperty Value has no data");
        return;
    }

    uint32_t *dataclean = data;

    /* _NET_WM_STRUT_PARTIAL */

    uint32_t left = dataclean[0];
    uint32_t right = dataclean[1];

    uint32_t top = dataclean[2];
    uint32_t bottom = dataclean[3];


    uint32_t left_start_y = dataclean[4];
    uint32_t left_end_y = dataclean[5];

    uint32_t right_start_y = dataclean[6];
    uint32_t right_end_y = dataclean[7];

    uint32_t top_start_x = dataclean[8];
    uint32_t top_end_x = dataclean[9];

    uint32_t bottom_start_x = dataclean[10];
    uint32_t bottom_end_x = dataclean[11];


    c->strutdepth[WMStrutDirectionLeft] = MIN(left, UINT16_MAX);
    c->strutdepth[WMStrutDirectionRight] = MIN(right, UINT16_MAX);

    c->strutdepth[WMStrutDirectionTop] = MIN(top, UINT16_MAX);
    c->strutdepth[WMStrutDirectionBottom] = MIN(bottom, UINT16_MAX);

    c->strutstart[WMStrutDirectionLeft] = MIN(left_start_y, UINT16_MAX);
    c->strutend[WMStrutDirectionLeft] = MIN(left_end_y, UINT16_MAX);

    c->strutstart[WMStrutDirectionRight] = MIN(right_start_y, UINT16_MAX);
    c->strutend[WMStrutDirectionRight] = MIN(right_end_y, UINT16_MAX);

    c->strutstart[WMStrutDirectionTop] = MIN(top_start_x, UINT16_MAX);
    c->strutend[WMStrutDirectionTop] = MIN(top_end_x, UINT16_MAX);

    c->strutstart[WMStrutDirectionBottom] = MIN(bottom_start_x, UINT16_MAX);
    c->strutend[WMStrutDirectionBottom] = MIN(bottom_end_x, UINT16_MAX);
}

void
updatetitle(Client *c, char *netwmname, char *wmname)
{
    if(c->wmname != wmname)
    {
        free(c->wmname);
        c->wmname = NULL;
    }

    if(c->netwmname != netwmname)
    {
        free(c->netwmname);
        c->netwmname = NULL;
    }

    c->wmname = wmname;
    c->netwmname = netwmname;
}

void
updatewindowprotocol(Client *c, XCBWMProtocols *protocols)
{
    setwmtakefocus(c, 0);
    setwmdeletewindow(c, 0);
    setwmsaveyourself(c, 0);

    if(protocols && protocols->atoms_len)
    {
        uint32_t i;
        XCBAtom atom;
        for(i = 0; i < protocols->atoms_len; ++i)
        {
            atom = protocols->atoms[i];
            if(atom == wmatom[WMTakeFocus])
            {   setwmtakefocus(c, 1);
            }
            else if(atom == wmatom[WMDeleteWindow])
            {   setwmdeletewindow(c, 1);
            }
            else if(atom == wmatom[WMSaveYourself])
            {   setwmsaveyourself(c, 1);
            }
        }
    }
}

void
updatewindowstate(Client *c, XCBAtom state, uint8_t add_remove_toggle)
{
    if(!state)
    {   return;
    }

    const u8 toggle = add_remove_toggle == 2;
    /* This is similiar to those Windows 10 dialog boxes that play the err sound and cant click anything else */
    if (state == netatom[NetWMStateModal])
    {
        if(toggle)
        {
            setmodal(c, !ISMODAL(c));
            setwtypedialog(c, !ISDIALOG(c));
        }
        else
        {
            setmodal(c, add_remove_toggle);
            setwtypedialog(c, add_remove_toggle);
        }
    }                                                           /* This is just syntax sugar, really its just a alias to NetWMStateAbove */
    else if (state == netatom[NetWMStateAbove] || state == netatom[NetWMStateAlwaysOnTop])
    {
        if(toggle)
        {   setalwaysontop(c, !ISALWAYSONTOP(c));
        }
        else
        {   setalwaysontop(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateDemandAttention])
    {
        if(toggle)
        {   seturgent(c, !ISURGENT(c));
        }
        else
        {   seturgent(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateFullscreen])
    {
        if(toggle)
        {   setfullscreen(c, !ISFULLSCREEN(c));
        }
        else
        {   setfullscreen(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateMaximizedHorz])
    {
        if(toggle)
        {
            if(DOCKEDHORZ(c))
            {
                unmaximizehorz(c);
                setmaximizedhorz(c, 0);
            }
            else
            {
                maximizehorz(c);
                setmaximizedhorz(c, 1);
            }
        }
        else
        {

            if(add_remove_toggle)
            {
                if(!ISMAXHORZ(c))
                {   maximizehorz(c);
                }
            }
            else
            {
                if(ISMAXHORZ(c))
                {   unmaximizehorz(c);
                }
            }
            setmaximizedhorz(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateMaximizedVert])
    {
        if(toggle)
        {
            if(DOCKEDVERT(c))
            {
                unmaximizevert(c);
                setmaximizedvert(c, 0);
            }
            else
            {
                maximizevert(c);
                setmaximizedvert(c, 1);
            }
        }
        else
        {
            if(add_remove_toggle)
            {
                if(!ISMAXVERT(c))
                {   maximizevert(c);
                }
            }
            else
            {
                if(ISMAXVERT(c))
                {   unmaximizevert(c);
                }
            }
            setmaximizedvert(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateSticky])
    {
        if(toggle)
        {   setsticky(c, !ISSTICKY(c));
        }
        else
        {   setsticky(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateBelow])
    {
        /* this is a wierd state to even configure so idk */
        if(toggle)
        {   setalwaysonbottom(c, !ISALWAYSONBOTTOM(c));
        }
        else
        {   setalwaysonbottom(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateSkipTaskbar])
    {
        if(toggle)
        {   setskiptaskbar(c, !SKIPTASKBAR(c));
        }
        else
        {   setskiptaskbar(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateSkipPager])
    {
        if(toggle)
        {   setskippager(c, !SKIPPAGER(c));
        }
        else
        {   setskippager(c, add_remove_toggle);
        }
    }
    else if (state == netatom[NetWMStateHidden])
    {   /* window manager sets this, ignore */
    }
    else if (state == netatom[NetWMStateFocused])
    {   /* window manager sets this, ignore */
    }
    else if (state == netatom[NetWMStateShaded])
    {
        if(toggle)
        {   setshaded(c, !ISSHADED(c));
        }
        else
        {   setshaded(c, add_remove_toggle);
        }
    }
    else
    {   char *name = GetAtomNameQuick(_wm.dpy, state);
        if(name)
        {   Debug("Atom type: %s", name);
        }
        else
        {   Debug0("Could not find type.");
        }
        free(name);
    }
}

void
updatewindowstates(Client *c, XCBAtom states[], uint32_t atomslength)
{
    if(!states)
    {   return;
    }

    /* bullshit client is trying to mess with us */
    u16 MAX_LIMIT = 1000;
    atomslength = MIN(atomslength, MAX_LIMIT);


    u32 i;
    for(i = 0; i < atomslength; ++i)
    {
        /* Even though the wm-spec says that we should remove things that arent in the list
         * The client will ussually tell us in clientmessage if its important.
         * It also says however that if its in the list assume its a prop so...
         */
        updatewindowstate(c, states[i], 1);
    }
}

void
updatewindowtype(Client *c, XCBAtom wtype, uint8_t add_remove_toggle)
{
    if(!wtype)
    {   return;
    }

    const u8 toggle = add_remove_toggle == 2;

    if (wtype == netatom[NetWMWindowTypeDesktop])
    {
        if(toggle)
        {   setwtypedesktop(c, !ISDESKTOP(c));
        }
        else
        {   setwtypedesktop(c, add_remove_toggle);
        }
        /* TODO */
    }
    else if (wtype == netatom[NetWMWindowTypeDock])
    {
        if(toggle)
        {   setwtypedock(c, !ISDOCK(c));
        }
        else
        {   setwtypedock(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeToolbar])
    {
        if(toggle)
        {   setwtypetoolbar(c, !ISTOOLBAR(c));
        }
        else
        {   setwtypetoolbar(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeMenu])
    {
        if(toggle)
        {   setwtypemenu(c, !ISMENU(c));
        }
        else
        {   setwtypemenu(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeUtility])
    {
        if(toggle)
        {   setwtypeutility(c, !ISUTILITY(c));
        }
        else
        {   setwtypeutility(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeSplash])
    {
        if(toggle)
        {   setwtypesplash(c, !ISSPLASH(c));
        }
        else
        {   setwtypesplash(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeDialog])
    {
        if(toggle)
        {   setwtypedialog(c, !ISDIALOG(c));
        }
        else
        {   setwtypedialog(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeDropdownMenu])
    {
        if(toggle)
        {   setwtypedropdownmenu(c, !ISDROPDOWNMENU(c));
        }
        else
        {   setwtypedropdownmenu(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypePopupMenu])
    {
        if(toggle)
        {   setwtypepopupmenu(c, !ISPOPUPMENU(c));
        }
        else
        {   setwtypepopupmenu(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeTooltip])
    {
        if(toggle)
        {   setwtypetooltip(c, !ISTOOLTIP(c));
        }
        else
        {   setwtypetooltip(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeNotification])
    {
        if(toggle)
        {   setwtypenotification(c, !ISNOTIFICATION(c));
        }
        else
        {   setwtypenotification(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeCombo])
    {
        if(toggle)
        {   setwtypecombo(c, !ISCOMBO(c));
        }
        else
        {   setwtypecombo(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeDnd])
    {
        if(toggle)
        {   setwtypednd(c, !ISDND(c));
        }
        else
        {   setwtypednd(c, add_remove_toggle);
        }
    }
    else if (wtype == netatom[NetWMWindowTypeNormal])
    {
        if(toggle)
        {   setwtypenormal(c, !ISNORMAL(c));
        }
        else
        {   setwtypenormal(c, add_remove_toggle);
        }
    }
    else
    {
        char *name = GetAtomNameQuick(_wm.dpy, wtype);
        if(name)
        {   Debug("Atom type: %s", name);
        }
        else
        {   Debug0("Could not find type.");
        }
        free(name);
    }
}

void
updatewindowtypes(Client *c, XCBAtom wtypes[], uint32_t atomslength)
{
    if(!wtypes)
    {   return;
    }
    /* bullshit client is trying to mess with us */
    u8 MAX_LIMIT = 255;
    atomslength = MIN(atomslength, MAX_LIMIT);

    i32 i;
    for(i = 0; i < atomslength; ++i)
    {
        /* wm-spec says that we should assume anythings in the list are props so we just pass into "add" */
        updatewindowtype(c, wtypes[i], 1);
    }

    updateallowedactions(c);
}

void
updatewmhints(Client *c, XCBWMHints *wmh)
{
    if(!wmh)
    {   return;
    }

    if(c == c->desktop->sel && (wmh->flags & XCB_WM_HINT_URGENCY))
    {
        wmh->flags &= ~XCB_WM_HINT_URGENCY;

        XCBSetWMHintsCookie(_wm.dpy, c->win, wmh);

        /* dont put seturgent() here cause that would just undo what we did and be recursive */
        SETFLAG(c->ewmhflags, WStateFlagDemandAttention, 0);
    }
    else
    {
        /* dont put seturgent() here cause that would just undo what we did and be recursive */
        SETFLAG(c->ewmhflags, WStateFlagDemandAttention, !!(wmh->flags & XCB_WM_HINT_URGENCY));
    }

    if(wmh->flags & XCB_WM_HINT_INPUT)
    {   setwtypeneverfocus(c, !wmh->input);
    }
    else
    {   setwtypeneverfocus(c, 0);
    }

    if(wmh->flags & XCB_WM_HINT_ICON_PIXMAP)
    {   /* update icon or something */
    }

    if(wmh->flags & XCB_WM_HINT_ICON_MASK)
    {   /* use flagged bits to asign icon shape */
    }
}

Client *
wintoclient(XCBWindow win)
{
    Client *c = getclienthash(win);

    if(c)
    {   return c;
    }

    /* malloc can fail some times so linear prob for client (unlikely), or it just doesnt exist. */
    Monitor *m;
    Desktop *desk;
    for(m = _wm.mons; m; m = nextmonitor(m))
    {
        for(desk = m->desktops; desk; desk = nextdesktop(desk))
        {
            for(c = startclient(desk); c; c = nextclient(c))
            {
                if(c->win == win || c->decor->win == win)
                {
                    Debug0("Found non hashed client.");
                    Debug0("Hashing...");
                    /* try and re-add it to the hasmap */
                    addclienthash(c, win);
                    return c;
                }
            }
        }
    }

    return c;
}

