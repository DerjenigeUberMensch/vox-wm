#include <stdint.h>
#include <string.h>
#include <xcb/xproto.h>

#include "XCB-TRL/xcb_trl.h"
#include "XCB-TRL/xcb_trl_types.h"
#include "keybind/keybind_definitions.h"
#include "keybind/keybinds.h"

#include "events.h"
#include "util.h"
#include "main.h"
#include "monitor.h"
#include "client.h"
#include "desktop.h"
#include "getprop.h"
#include "settings.h"
#include "floating.h"
#include "actions.h"
#include "bar.h"
#include "interactive.h"

extern WM _wm;
extern UserSettings _cfg;
extern XCBAtom netatom[NetLast];
extern XCBAtom wmatom[WMLast];
extern XCBAtom motifatom;

extern XCBAtom wmsnatom;
extern XCBAtom versionatom;
extern XCBAtom targetsatom;
extern XCBAtom timestampatom;
extern XCBAtom atompairatom;
extern XCBAtom multipleatom;

extern XCBTimestamp wmsntime;

extern void xerror(XCBDisplay *display, XCBGenericError *error);

void (*handler[XCBLASTEvent]) (XCBEvent *) =
{
    /* Keyboard */
    [XCB_KEY_PRESS] = keypress,
    [XCB_KEY_RELEASE] = keyrelease,
    /* Pointer */
    [XCB_BUTTON_PRESS] = buttonpress,
    [XCB_BUTTON_RELEASE] = buttonrelease,
    [XCB_MOTION_NOTIFY] = motionnotify,
    /* Win Crossing */
    [XCB_ENTER_NOTIFY] = enternotify,
    [XCB_LEAVE_NOTIFY] = leavenotify,
    /* Input focus */
    [XCB_FOCUS_IN] = focusin,
    [XCB_FOCUS_OUT] = focusout,
    /* keymap state notification */
    [XCB_KEYMAP_NOTIFY] = keymapnotify,
    /* Exposure */
    [XCB_EXPOSE] = expose,
    [XCB_GRAPHICS_EXPOSURE] = graphicsexpose,
    [XCB_NO_EXPOSURE] = noexpose,
    /* structure control */
    [XCB_CONFIGURE_REQUEST] = configurerequest,
    [XCB_CIRCULATE_REQUEST] = circulaterequest,
    [XCB_MAP_REQUEST] = maprequest,
    [XCB_RESIZE_REQUEST] = resizerequest,

    /* window state notify */
    [XCB_CIRCULATE_NOTIFY] = circulatenotify,
    [XCB_CONFIGURE_NOTIFY] = configurenotify,
    [XCB_CREATE_NOTIFY] = createnotify,
    [XCB_DESTROY_NOTIFY] = destroynotify,
    [XCB_GRAVITY_NOTIFY] = gravitynotify,
    [XCB_MAP_NOTIFY] = mapnotify,
    [XCB_MAPPING_NOTIFY] = mappingnotify,
    [XCB_UNMAP_NOTIFY] = unmapnotify,
    [XCB_VISIBILITY_NOTIFY] = visibilitynotify,
    [XCB_REPARENT_NOTIFY] = reparentnotify,
    /* colour map state notify */
    [XCB_COLORMAP_NOTIFY] = colormapnotify,
    /* client communication */
    [XCB_CLIENT_MESSAGE] = clientmessage,
    [XCB_PROPERTY_NOTIFY] = propertynotify,
    [XCB_SELECTION_CLEAR] = selectionclear,
    [XCB_SELECTION_NOTIFY] = selectionnotify,
    [XCB_SELECTION_REQUEST] = selectionrequest,
    [XCB_GE_GENERIC] = genericevent,
    [XCB_NONE] = errorhandler,
};

static XCBWindow
GET_EVENT_TARGET(XCBWindow eventwin, XCBWindow eventchild)
{
    return eventwin;
    /*
    if(eventchild == XCBNone)
    {   return eventwin;
    }

    Client *c = wintoclient(eventchild);

    if(likely(c))
    {   return eventchild;
    }

    Debug0("Parent frame container used by another application...");

    return eventwin;
    */
}

static XCBWindow
PROPOGATE_FRAME_WINDOW_EVENT(XCBEvent *ev, XCBWindow eventwin, XCBWindow eventchild, uint32_t eventmask)
{
    XCBWindow target = GET_EVENT_TARGET(eventwin, eventchild);

    /*
    if(target != eventwin)
    {
        XCBSendEvent(_wm.dpy, target, false, eventmask, (const char *)ev);
        return XCB_NONE;
    }
    */

    return target;
}

void
keypress(XCBEvent *event)
{
    XCBKeyPressEvent *ev        = &event->xkey;
    const i16 rootx             = ev->root_x;
    const i16 rooty             = ev->root_y;
    const i16 eventx            = ev->event_x;
    const i16 eventy            = ev->event_y;
    const u16 state             = ev->state;
    const XCBWindow eventroot   = ev->root;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow eventchild  = ev->child;
    const u8 samescreen         = ev->same_screen;
    const XCBKeyCode keydetail  = ev->detail;
    const XCBTimestamp tim      = ev->time;

    (void)rootx;
    (void)rooty;
    (void)eventx;
    (void)eventy;
    (void)eventroot;
    (void)eventwin;
    (void)eventchild;
    (void)samescreen;
    (void)tim;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBKeyPressMask);

    if(target == XCBNone)
    {   return;
    }

    const u32 cleanstate = CLEANMASK(state);
    u8 sync = 0;

    bool ret = WMKeybindHandler(cleanstate, keydetail, WM_INPUT_PRESS, false, event);

    sync = ret;

    /*
    Debug("%s", ret ? "true" : "false");
    */

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
keyrelease(XCBEvent *event)
{
    XCBKeyReleaseEvent *ev      = &event->xkey;
    const i16 rootx             = ev->root_x;
    const i16 rooty             = ev->root_y;
    const i16 eventx            = ev->event_x;
    const i16 eventy            = ev->event_y;
    const u16 state             = ev->state;
    const XCBWindow eventroot   = ev->root;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow eventchild  = ev->child;
    const u8 samescreen         = ev->same_screen;
    const XCBKeyCode keydetail  = ev->detail;
    const XCBTimestamp tim      = ev->time;

    (void)rootx;
    (void)rooty;
    (void)eventx;
    (void)eventy;
    (void)eventroot;
    (void)eventwin;
    (void)eventchild;
    (void)samescreen;
    (void)tim;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBKeyReleaseMask);

    if(target == XCBNone)
    {   return;
    }

    const u32 cleanstate = CLEANMASK(state);
    u8 sync = 0;

    bool ret = WMKeybindHandler(cleanstate, keydetail, WM_INPUT_RELEASE, false, event);

    sync = ret;

    /*
    Debug("%s", ret ? "true" : "false");
    */

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
buttonpress(XCBEvent *event)
{
    XCBButtonPressEvent *ev     = &event->xbutton;
    const i16 rootx             = ev->root_x;
    const i16 rooty             = ev->root_y;
    const i16 eventx            = ev->event_x;
    const i16 eventy            = ev->event_y;
    const u16 state             = ev->state;
    const XCBWindow eventroot   = ev->root;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow eventchild  = ev->child;
    const u8 samescreen         = ev->same_screen;
    const XCBKeyCode keydetail  = ev->detail;
    const XCBTimestamp tim      = ev->time;

    (void)rootx;
    (void)rooty;
    (void)eventx;
    (void)eventy;
    (void)eventroot;
    (void)eventchild;
    (void)samescreen;
    (void)tim;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBButtonPressMask);

    const i32 cleanstate = CLEANMASK(state);

    u8 sync = 0;
    Monitor *m = NULL;

    /* focus monitor if necessary */
    /* xrandr may assign multiple montiors to the same root
     *
     * TODO: Test out if removing this line matters, techcnailly focus should handle it but a client may exists not
     */
    if ((m = recttomon(rootx, rooty, 1, 1)))
    {   setmonsel(m);
    }

    Client *c;

    if((c = wintoclient(target)))
    {
        focus(c);
        arrangeq(c->desktop);
        XCBAllowEvents(_wm.dpy, XCB_ALLOW_REPLAY_POINTER, XCB_CURRENT_TIME);
        sync = 1;
    }
    /* ignore requests on the root window */
    else if(target == _wm.root)
    {
        /* someone clicked root */  /* Spec says this shouldnt happen but some windows spoof root and sometimes do wierd things */
        if(eventchild == XCBNone || unlikely(eventchild == _wm.root))
        {
            /* set focus to root, but still maintain the selected client.
             * This makes it "seem" like we unfocused the window while still maintaing correct stack order.
             */
            if(_wm.selmon->desksel->sel)
            {   unfocus(_wm.selmon->desksel->sel, 1);
            }
        }

        sync = 1;
    }
    /* some windows dont manage because they dont work or are override redirects */
    else if(!IS_WM_WINDOW(target))
    {
        /* if no selected window, this should just set input focus to root, failsafe for above basically */
        XCBSetInputFocus(_wm.dpy, target, XCB_INPUT_FOCUS_POINTER_ROOT, XCB_CURRENT_TIME);
        XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetActiveWindow], XCB_ATOM_WINDOW, 32, XCBPropModeReplace, (unsigned char *)&(target), 1);
        /* shouldnt need to sync, but too lazy to test */
        sync = 1;
    }

    sync += !!WMKeybindHandler(cleanstate, keydetail, WM_INPUT_PRESS, true, event);

    if(sync)
    {   XCBFlush(_wm.dpy);
    }

    Debug("ButtonPress: (x: %d, y: %d) [%u]", rootx, rooty, target);
}

void
buttonrelease(XCBEvent *event)
{
    XCBButtonReleaseEvent *ev   = &event->xbutton;
    const i16 rootx             = ev->root_x;
    const i16 rooty             = ev->root_y;
    const i16 eventx            = ev->event_x;
    const i16 eventy            = ev->event_y;
    const u16 state             = ev->state;
    const XCBWindow eventroot   = ev->root;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow eventchild  = ev->child;
    const u8 samescreen         = ev->same_screen;
    const XCBKeyCode keydetail  = ev->detail;
    const XCBTimestamp tim      = ev->time;


    (void)rootx;
    (void)rooty;
    (void)eventx;
    (void)eventy;
    (void)eventroot;
    (void)eventwin;
    (void)eventchild;
    (void)samescreen;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBButtonReleaseMask);

    if(target == XCBNone)
    {   return;
    }

    const i32 cleanstate = CLEANMASK(state);
    u8 sync = 0;

    sync += !!WMKeybindHandler(cleanstate, keydetail, WM_INPUT_RELEASE, true, event);

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
motionnotify(XCBEvent *event)
{
    XCBMotionNotifyEvent *ev    = &event->xmotion;
    const i16 rootx             = ev->root_x;
    const i16 rooty             = ev->root_y;
    const i16 eventx            = ev->event_x;
    const i16 eventy            = ev->event_y;
    const u16 state             = ev->state;
    const XCBWindow eventroot   = ev->root;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow eventchild  = ev->child;
    const u8 samescreen         = ev->same_screen;
    const XCBKeyCode keydetail  = ev->detail;
    const XCBTimestamp tim      = ev->time;


    (void)eventx;
    (void)eventy;
    (void)eventroot;
    (void)state;
    (void)eventchild;
    (void)samescreen;
    (void)keydetail;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBPointerMotionMask);

    if(target == XCBNone)
    {   return;
    }

    u8 sync = 0;
    static Monitor *mon = NULL;
    Monitor *m = recttomon(rootx, rooty, 1, 1);

    //Debug("(x: %d, y: %d)", rootx, rooty);
    //Debug("(w: %d, h: %d)", XCBDisplayWidth(_wm.dpy, _wm.screen), XCBDisplayHeight(_wm.dpy, _wm.screen));

    /* technically this is a dangling pointer but its a quick fix since this helps prevent uncessary arrange requests
     * (mostly a issue on Xephyr resizes)
     */
    if(m && m != mon && m != _wm.selmon)
    {
        setmonsel(m);
        /* make sure to also focus the client currently in focus. */
        focus(NULL);
        sync = 1;
    }

    mon = m;

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
enternotify(XCBEvent *event)
{
    XCBEnterNotifyEvent *ev         = &event->xcrossing;
    const uint8_t detail            = ev->detail;
    const XCBTimestamp tim          = ev->time;
    const XCBWindow eventroot       = ev->root;
    const XCBWindow eventwin        = ev->event;
    const XCBWindow eventchild      = ev->child;
    const int16_t rootx             = ev->root_x;
    const int16_t rooty             = ev->root_y;
    const int16_t eventx            = ev->event_x;
    const int16_t eventy            = ev->event_y;
    const uint16_t state            = ev->state;
    const uint8_t mode              = ev->mode;
    const uint8_t samescreenfocus   = ev->same_screen_focus;


    (void)detail;
    (void)eventroot;
    (void)eventwin;
    (void)eventchild;
    (void)rootx;
    (void)rooty;
    (void)eventx;
    (void)eventy;
    (void)state;
    (void)mode;
    (void)samescreenfocus;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBEnterWindowMask);

    if(target == XCBNone)
    {   return;
    }

    Client *c;
    Monitor *m;
    u8 sync = 0;

    if((mode != XCB_NOTIFY_MODE_NORMAL || detail == XCB_NOTIFY_DETAIL_INFERIOR) && target != _wm.root)
    {   return;
    }

    c = wintoclient(target);

    if(c)
    {   m = c->desktop->mon;
    }
    else
    {
        /* this line saves a query to the server */
        if(target == _wm.root)
        {    m = recttomon(rootx, rooty, 1, 1);
        }
        else
        {   m = wintomon(target);
        }
    }

    u32 hoverfocus = USGetSetting(&_cfg, HoverFocus).data8[0];

    if(c && CANFOCUS(c) && (m != _wm.selmon || !ISFOCUSED(c)) && hoverfocus)
    {
        focus(c);
        sync = 1;
    }
    else if(m && m != _wm.selmon)
    {
        setmonsel(m);
        focus(NULL);
        sync = 1;
    }

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
leavenotify(XCBEvent *event)
{
    XCBLeaveNotifyEvent *ev         = &event->xcrossing;
    const uint8_t detail            = ev->detail;
    const XCBTimestamp tim          = ev->time;
    const XCBWindow eventroot       = ev->root;
    const XCBWindow eventwin        = ev->event;
    const XCBWindow eventchild      = ev->child;
    const int16_t rootx             = ev->root_x;
    const int16_t rooty             = ev->root_y;
    const int16_t eventx            = ev->event_x;
    const int16_t eventy            = ev->event_y;
    const uint16_t state            = ev->state;
    const uint8_t mode              = ev->mode;
    const uint8_t samescreenfocus   = ev->same_screen_focus;

    (void)detail;
    (void)eventroot;
    (void)eventwin;
    (void)eventchild;
    (void)rootx;
    (void)rooty;
    (void)eventx;
    (void)eventy;
    (void)state;
    (void)mode;
    (void)samescreenfocus;

    _wm.lastservertime = tim;

    XCBWindow target = PROPOGATE_FRAME_WINDOW_EVENT(event, eventwin, eventchild, XCBLeaveWindowMask);

    if(target == XCBNone)
    {   return;
    }
}

/* Some clients in X, steal focus by forcefully grabbing the pointer OR keyboard and thus results in things where
 * You can be typing in your terminal and a browser or FUCKING UNITY. Uses their powers to grab focus not using the normal method
 * This is impossible in wayland, so yeah X fix I guess.
 */
 /*
 * TODO: Verify actual server focus before restoring.
 * TODO: Verify modal/dialog ownership.
 * TODO: Prevent infinite focus correction loops.
 * TODO: Revalidate deferred focus changes after keyboard grabs.
 */
void
focusin(XCBEvent *event)
{
    XCBFocusInEvent *ev         = &event->xfocus;
    const u8 detail             = ev->detail;
    const XCBWindow eventwin    = ev->event;
    const u8 mode               = ev->mode;

    if(XCB_EVENT_SENT(event))
    {
        DebugWarn("A client attempted to spoof a focusin event, for whatever reason...");
        return;
    }

    u8 sync = 0;

    if(mode != XCB_NOTIFY_MODE_NORMAL)
    {   Debug("FocusIn: window=[%u] mode=%u detail=%u", eventwin, mode, detail);
    }

    switch(mode)
    {
        /* app changed focus normally (for once) */
        case XCB_NOTIFY_MODE_NORMAL:
            /* The actual focus changed while the keyboard was grabbed.
             * Deny the new focus because users might be confused on why their
             * app suddenly doesnt have keyboard input
             */
        case XCB_NOTIFY_MODE_WHILE_GRABBED:
            break;
        /* keyboard was ungrabbed, ignore because X should be focused correctly probably */
        case XCB_NOTIFY_MODE_UNGRAB:
        /* the application grabbed the keyboard for input but did not steal focus, (popup windwos or something) */
        case XCB_NOTIFY_MODE_GRAB:
            return;
        default:
            DebugWarn("Unknown focus mode: %d", mode);
            return;
    }

    switch(detail)
    {
        /* if some app grabs keyboard focus, and the pointer moves to another app (and clicks or something),
         * as of now we ignore since we cant really do anything about it,
         * This can also hapen if a window becomes unviewble (race or X imploding)
         * see XCB_NOTIFY_DETAIL_NONLINEAR
         */
        case XCB_NOTIFY_DETAIL_POINTER:
        /* THIS tehcnically is just hover focus except we dont control it and the XServer just focuses whatever client is currnetly under the mouse
         * Keyboard should tehcnicaly be consdiered to be on another window possibly, but this shoudlnt matter that much.
         */
        case XCB_NOTIFY_DETAIL_POINTER_ROOT:
        /* This means that we lost focus somehow see POINTER_ROOT and NONLINEAR_VIRTUAL */
        case XCB_NOTIFY_DETAIL_NONE:
            return;
        /* focus went from root to application to a sub window, this should be just ignored...
         * .. but, isnt because we probaly dont manage that sub window and thus need to actually
         * focus it directly... why.
         */
        case XCB_NOTIFY_DETAIL_VIRTUAL:
        /* another app decided to change focus, to another app but this occured from root I think */
        case XCB_NOTIFY_DETAIL_NONLINEAR_VIRTUAL:
        /* the app focused one of its inner child windows which basically means its still focused on the app
         * (nothing happened)
         */
        case XCB_NOTIFY_DETAIL_ANCESTOR:
        /* DETAIL_ANCESTOR, but basically the app is handling focus between itself and is normally fine (normally) */
        case XCB_NOTIFY_DETAIL_INFERIOR:
        /* another app decided to change focus, to another app
         * This could mean that its being stolen by another app rightfully, but not guranteed
         * Since the siblings of the same app could the recepients
         */
        case XCB_NOTIFY_DETAIL_NONLINEAR:
            break;
        default:
            DebugWarn("Unknown focus detail: %d", detail);
            return;
    }

    Client *cnew = wintoclient(eventwin);

    /* make sure client is valid */
    if(!cnew || !ISMAPPED(cnew) || !CANFOCUS(cnew))
    {   return;
    }

    /* save on requests if we are already there. */
    if(ISSELECTED(cnew) && ISFOCUSED(cnew))
    {   return;
    }

    /* FIXME:L This is from focus() and may change ?IMPORTANT? */

    focusrealize(cnew);

    Desktop *desk = cnew->desktop;
    Client *csel = desk->sel;

    if(csel && csel != cnew && ISFOCUSED(csel))
    {   unfocus(csel, 0);
    }

    if(ISURGENT(cnew))
    {   seturgent(cnew, 0);
    }

    desk->sel = cnew;

    grabbuttons(cnew, 1);
    updatebordercol(cnew);

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetActiveWindow],
                XCB_ATOM_WINDOW, 32, XCBPropModeReplace,
                &cnew->win, 1
                );

    setclientnetstate(cnew, netatom[NetWMStateFocused], 1);

    SETFLAG(cnew->ewmhflags, WStateFlagFocused, 1);

    sync = 1;

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
focusout(XCBEvent *event)
{
    XCBFocusOutEvent *ev         = &event->xfocus;
    const u8 detail              = ev->detail;
    const XCBWindow eventwin     = ev->event;
    const u8 mode                = ev->mode;

    if(XCB_EVENT_SENT(event))
    {
        DebugWarn("A client attempted to spoof a focusout event, for whatever reason...");
        return;
    }

    /* focusout doesnt need to handle non-normal or while-grabbed modes */
    if(mode != XCB_NOTIFY_MODE_NORMAL && mode != XCB_NOTIFY_MODE_WHILE_GRABBED)
    {   return;
    }

    switch(detail)
    {
        case XCB_NOTIFY_DETAIL_POINTER:
        case XCB_NOTIFY_DETAIL_POINTER_ROOT:
        /* parent lost focus to a child, either another app took it or it went up the chain and this can be ignored */
        case XCB_NOTIFY_DETAIL_INFERIOR:
        case XCB_NOTIFY_DETAIL_NONE:
            return;
        case XCB_NOTIFY_DETAIL_ANCESTOR:
        case XCB_NOTIFY_DETAIL_NONLINEAR:
        case XCB_NOTIFY_DETAIL_VIRTUAL:
        case XCB_NOTIFY_DETAIL_NONLINEAR_VIRTUAL:
            break;
        default:
            DebugWarn("Unknown focusout detail: %d", detail);
            return;
    }

    Client *c = wintoclient(eventwin);
    XCBWindow empty = XCB_NONE;

    /* ignore if another client already claimed focus */
    if(!c || !ISFOCUSED(c))
    {   return;
    }

    /* Clear out the currently active window if we are still focused on it
     * BUt dont revert to root.
     */

    unfocus(c, 0);

    XCBChangeProperty(_wm.dpy, _wm.root, netatom[NetActiveWindow], XCB_ATOM_WINDOW, 32, XCBPropModeReplace, &empty, 1);

    XCBFlush(_wm.dpy);
}

void
keymapnotify(XCBEvent *event)
{
    XCBKeymapNotifyEvent *ev    = &event->xkeymap;
    u8 *eventkeys               = ev->keys;        /* DONOT FREE */

    (void)eventkeys;
}

void
expose(XCBEvent *event)
{
    XCBExposeEvent *ev      = &event->xexpose;
    const XCBWindow win     = ev->window;
    const i16 x             = ev->x;
    const i16 y             = ev->y;
    const u16 w             = ev->width;
    const u16 h             = ev->height;
    const u16 count         = ev->count;


    (void)win;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)count;

}

void
graphicsexpose(XCBEvent *event)
{
    XCBGraphicsExposureEvent *ev= &event->xgraphicsexpose;
    const i16 x                 = ev->x;
    const i16 y                 = ev->y;
    const u16 w                 = ev->width;
    const u16 h                 = ev->height;
    const u16 count             = ev->count;
    const XCBDrawable drawable  = ev->drawable;
    const u8 majoropcode        = ev->major_opcode;
    const u16 minoropcode       = ev->minor_opcode;


    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)count;
    (void)drawable;
    (void)majoropcode;
    (void)minoropcode;
}

void
noexpose(XCBEvent *event)
{
    XCBNoExposureEvent *ev  = &event->xnoexpose;
    XCBDrawable drawable    = ev->drawable;

    (void)drawable;
}

void
circulaterequest(XCBEvent *event)
{
    XCBCirculateRequestEvent *ev= &event->xcirculaterequest;
    const XCBWindow win         = ev->window;
    const XCBWindow eventwin    = ev->event;
    const u8 place              = ev->place;

    (void)eventwin;

    XCBEvent gev = {0};

    XCBConfigureRequestEvent *config = &gev.xconfigurerequest;

    /* tehcnically shouldnt be needed to set 0 but just in case we change impl down the line */
    config->parent = eventwin;

    config->response_type = XCB_CONFIGURE_REQUEST;
    config->window = win;
    config->value_mask = XCB_CONFIG_WINDOW_STACK_MODE;

    switch(place)
    {
        case XCB_PLACE_ON_TOP:
            config->stack_mode = XCB_STACK_MODE_ABOVE;
            Debug("Circulate Up: [%u] ", win);
            break;
        case XCB_PLACE_ON_BOTTOM:
            config->stack_mode = XCB_STACK_MODE_BELOW;
            Debug("Circulate Down: [%u] ", win);
            break;
        default:
            Debug("Circulate Unknown: [%u] ", win);
            return;
    }

    configurerequest(&gev);
}

void
configurerequest(XCBEvent *event)
{
    XCBConfigureRequestEvent *ev= &event->xconfigurerequest;
    const i16 x                 = ev->x;
    const i16 y                 = ev->y;
    const u16 w                 = ev->width;
    const u16 h                 = ev->height;
    const u16 bw                = ev->border_width;
    const u16 mask              = ev->value_mask;
    const u8  stack             = ev->stack_mode;
    const XCBWindow win         = ev->window;
    const XCBWindow parent      = ev->parent;
    const XCBWindow sibling     = ev->sibling;

    (void)parent;

    Client *c;
    u8 sync = 0;
    u8 restack = 0;
    u8 geom = 0;

    XCBWindow target = win;

    if((c = wintoclient(target)))
    {
        /* we need to notify the client even if we make no changes */
        const i16 oldx = c->x;
        const i16 oldy = c->y;
        const u16 oldw = c->w;
        const u16 oldh = c->h;
        const u16 oldbw = c->bw;

        i32 rx = c->x;
        i32 ry = c->y;
        i32 rw = c->w;
        i32 rh = c->h;

        if(ISDESKTOP(c))
        {
            if(mask & XCB_CONFIG_WINDOW_X)
            {   rx = x;
            }
            if(mask & XCB_CONFIG_WINDOW_Y)
            {   ry = y;
            }
            if(mask & XCB_CONFIG_WINDOW_WIDTH)
            {   rw = MAX(w, 1);
            }
            if(mask & XCB_CONFIG_WINDOW_HEIGHT)
            {   rh = MAX(h, 1);
            }

            Monitor *m = recttomon(rx, ry, rw, rh);

            if(m && m != c->desktop->mon)
            {   setclientdesktop(c, m->desksel);
            }

            resizeclient(c, rx, ry, rw, rh);
            configure(c);
            arrangeq(c->desktop);
            sync = 1;
            goto SYNC;
        }

        if(mask & XCB_CONFIG_WINDOW_BORDER_WIDTH)
        {                           /* Border width should NEVER be bigger than the screen */
            setborderwidth(c, bw);
            updateborderwidth(c);
        }
        /* dwm is a dirty liar
         * rx = m->mx + x
         * is wrong
         */
        if(mask & XCB_CONFIG_WINDOW_X)
        {   rx = x;
        }
        if(mask & XCB_CONFIG_WINDOW_Y)
        {   ry = y;
        }
        if(mask & XCB_CONFIG_WINDOW_WIDTH)
        {   rw = MAX(1, w);
        }
        if(mask & XCB_CONFIG_WINDOW_HEIGHT)
        {   rh = MAX(1, h);
        }
        if(mask & XCB_CONFIG_WINDOW_STACK_MODE)
        {
            /* UNUSED, we do our own restacking */
            /*
            XCBWindowChanges wc;
            const uint32_t modemask = XCB_CONFIG_WINDOW_STACK_MODE | (mask & XCB_CONFIG_WINDOW_SIBLING);
            wc.stack_mode = ev->stack_mode;
            wc.sibling = ev->sibling;
            XCBConfigureWindow(_wm.dpy, c->win, modemask, &wc);
            */
            if(mask & XCB_CONFIG_WINDOW_SIBLING)
            {
                Client *c1 = wintoclient(ev->sibling);

                /* do not make comparsions on self reference or clients on different desktops */
                if(c1 && (c1 == c || c1->desktop != c->desktop))
                {   c1 = NULL;
                }

                switch(stack)
                {
                    case XCB_STACK_MODE_ABOVE:
                        if(c1)
                        {
                            attachfocusbefore(c1, c);
                            restack = 1;
                        }
                        Debug("Raised Client: [%u] above [%u]", c->win, ev->sibling);
                        break;
                    case XCB_STACK_MODE_BELOW:
                        if(c1)
                        {
                            attachfocusafter(c1, c);
                            restack = 1;
                        }
                        Debug("Lowered Client: [%u] below [%u]", c->win, ev->sibling);
                        break;
                    case XCB_STACK_MODE_TOP_IF:
                        if(c1 && OVERLAPSCLIENT(c, c1) && stackpriority(c, c1))
                        {
                            raisefocus(c);
                            restack = 1;
                        }
                        Debug("Raised Client: [%u] above stack from [%u]", c->win, ev->sibling);
                        break;
                    case XCB_STACK_MODE_BOTTOM_IF:
                        if(c1 && OVERLAPSCLIENT(c, c1) && stackpriority(c1, c))
                        {
                            if(c->desktop->flast != c)
                            {
                                attachfocusafter(c->desktop->flast, c);
                                restack = 1;
                            }
                        }
                        Debug("Lowerd Client: [%u] below stack from [%u]", c->win, ev->sibling);
                        break;
                    case XCB_STACK_MODE_OPPOSITE:
                        if(c1 && OVERLAPSCLIENT(c, c1))
                        {
                            if(stackpriority(c, c1))
                            {
                                raisefocus(c);
                                restack = 1;
                            }
                            else if(stackpriority(c1, c))
                            {
                                if(c->desktop->flast != c)
                                {
                                    attachfocusafter(c->desktop->flast, c);
                                    restack = 1;
                                }
                            }
                        }
                        Debug("Flipped Client: [%u] flipped one to bottom [%u]", c->win, ev->sibling);
                        break;
                }
            }
            else
            {
                switch(stack)
                {
                    case XCB_STACK_MODE_ABOVE:
                        raisefocus(c);
                        restack = 1;
                        Debug("Raised Client: [%u] above stack", c->win);
                        break;
                    case XCB_STACK_MODE_BELOW:
                        if(c->desktop->flast != c)
                        {
                            attachfocusafter(c->desktop->flast, c);
                            restack = 1;
                        }
                        Debug("Lowered Client: [%u] below stack", c->win);
                        break;
                    case XCB_STACK_MODE_TOP_IF:
                        raisefocus(c);
                        restack = 1;
                        Debug("Raised Client: [%u] above stack if occluded", c->win);
                        break;
                    case XCB_STACK_MODE_BOTTOM_IF:
                        if(c->desktop->flast != c)
                        {
                            attachfocusafter(c->desktop->flast, c);
                            restack = 1;
                        }
                        Debug("Lowerd Client: [%u] below stack if occluded", c->win);
                        break;
                    case XCB_STACK_MODE_OPPOSITE:
                        if(c->desktop->flast != c)
                        {   attachfocusafter(c->desktop->flast, c);
                        }
                        else
                        {   raisefocus(c);
                        }
                        restack = 1;
                        Debug("Flipped Client: [%u] XORed stack if occluded (Above if so, Below if not)", c->win);
                        break;
                }
            }
        }

        const u16 geommask = XCB_CONFIG_WINDOW_X|XCB_CONFIG_WINDOW_Y|XCB_CONFIG_WINDOW_WIDTH|XCB_CONFIG_WINDOW_HEIGHT;

        geom = mask & (geommask | XCB_CONFIG_WINDOW_BORDER_WIDTH);

        if(geom)
        {
             /* If an Application requests just a new size, its reference point does not move.
              * So for example if client window has win_gravity SouthEastGravity and is resized,
              * the bottom right corner of its frame will not move but instead the top left corner will be adjusted by the difference in size.
              * https://specifications.freedesktop.org/wm/latest-single/#id-1.10.8
              */

            i32 oldgx = 0;
            i32 oldgy = 0;
            i32 newgx = 0;
            i32 newgy = 0;

            applygravity(c->gravity, &oldgx, &oldgy, c->w, c->h, oldbw);
            applygravity(c->gravity, &newgx, &newgy, rw, rh, c->bw);

            if(!(mask & XCB_CONFIG_WINDOW_X))
            {   rx += oldgx - newgx;
            }

            if(!(mask & XCB_CONFIG_WINDOW_Y))
            {   ry += oldgy - newgy;
            }

            /* sometimes clients resend data for no reason using resizerequest() because they think we dont a good enough job
             * at doing our literal only job, which breaks resizing so we skip the ones that are the same fixing
             * 1. broken resizes
             * 2. we later detect broken resizse again in the other one
             *
             * HEY YOU, YES YOU
             * Are you Experiencing trouble with alacritty or RUST APPS?
             * Have you considered winit changing window size based on DPI when moving windows for seemingly no reason?
             * Well your in luck because thats EXACTLY what its doing, so please ignore.
             */
            if(rx != c->x || ry != c->y || rw != c->w || rh != c->h)
            {
                Monitor *oldmon = recttomon(c->x, c->y, c->w, c->h);
                Monitor *newmon = recttomon(rx, ry, rw, rh);

                /* ARE WE between monitors????????????? */
                bool ignoreAutoFloat = oldmon != newmon || oldmon != c->desktop->mon || rectmoncount(c->x, c->y, c->w, c->h) > 1 || rectmoncount(rx, ry, rw, rh) > 1;

                resizeclient(c, rx, ry, rw, rh);

                /* idk make look better lazy */
                if(ignoreAutoFloat || !(mask & geommask))
                {   (void)0;
                }
                else if(!SHOULDBEFLOATING(c))
                {
                    if(ISFLOATING(c))
                    {
                        setfloating(c, 0);
                        restack = 1;
                    }

                    DebugLog("Did not ignore");
                }
                else
                {
                    /* these checks are so we maintain wasfloating correctly without messing everything up */
                    if(!ISFLOATING(c) && !DOCKED(c))
                    {
                        setfloating(c, 1);
                        restack = 1;
                    }
                    DebugLog("Did not ignore");
                }
            }
        }

        /* stack order changed update it */
        if(restack)
        {   arrange(c->desktop);
        }

        /* notify client no changes were made that they requested */
        if(c->x == oldx && c->y == oldy && c->w == oldw && c->h == oldh)
        {   configure(c);
        }

        sync = 1;
    }
    else
    {
        XCBWindowChanges wc;
        wc.x = x;
        wc.y = y;
        wc.width = w;
        wc.height = h;
        wc.border_width = bw;
        wc.sibling = sibling;
        wc.stack_mode = stack;
        XCBConfigureWindow(_wm.dpy, target, mask, &wc);
        sync = 1;
    }
SYNC:
    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
maprequest(XCBEvent *event)
{
    XCBMapRequestEvent *ev  = &event->xmaprequest;
    const XCBWindow parent  = ev->parent;
    const XCBWindow win     = ev->window;

    (void)parent;

    u8 sync = 0;

    Client *c = wintoclient(win);

    if(c)
    {
        setmapstate(c, WMMapStateMapped);
        setwtypemapnormal(c, 1);
        sethidden(c, 0);
        setclientstate(c, XCB_WINDOW_NORMAL_STATE);
        showhide(c);
        XCBMapWindow(_wm.dpy, c->win);
        arrange(c->desktop);
        sync = 1;
    }
    else
    {   PropListen(_wm.dpy, win, PropManage);
    }

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}
/* popup windows sometimes need this */
void
resizerequest(XCBEvent *event)
{
    XCBResizeRequestEvent *ev   = &event->xresizerequest;
    const XCBWindow win         = ev->window;
    const u16 w                 = ev->width;
    const u16 h                 = ev->height;

    XCBEvent gev;

    memset(&gev, 0, sizeof(gev));

    XCBConfigureRequestEvent *config = &gev.xconfigurerequest;

    config->response_type = XCB_CONFIGURE_REQUEST;
    config->sequence = XCBNone;
    config->window = win;
    config->width = w;
    config->height = h;
    config->value_mask = XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT;

    configurerequest(&gev);
}

void
circulatenotify(XCBEvent *event)
{
    XCBCirculateNotifyEvent *ev = &event->xcirculate;
    const u8 place              = ev->place;
    const XCBWindow win         = ev->window;
    const XCBWindow eventwin    = ev->event;

    (void)place;
    (void)win;
    (void)eventwin;
}

/* These events are mostly just Info events of stuff that has happened already
 * so this tells that happened (x/y/w/h) and only tells that (AKA sends this event)
 * if we sucesfully did that action So we only really need to check root events here
 * cause this only occurs on sucesfull actions
 */
void
configurenotify(XCBEvent *event)
{
    XCBConfigureNotifyEvent *ev = &event->xconfigure;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow win         = ev->window;
    const XCBWindow abovesibling= ev->above_sibling;
    const i16 x                 = ev->x;
    const i16 y                 = ev->y;
    const u16 w                 = ev->width;
    const u16 h                 = ev->height;
    const u16 borderwidth       = ev->border_width;
    const u8 overrideredirect   = ev->override_redirect;

    (void)eventwin;
    (void)abovesibling;
    (void)x;
    (void)y;
    (void)borderwidth;

    u8 sync = 0;

    /* prevent client spoofing configure notify events */
    if(XCB_EVENT_SENT(event))
    {
        /* no debug for now since we also send spoofed events and are subscribed to them lmafo */
        return;
    }

    if(win == _wm.root)
    {
        u8 dirty;
        dirty = (_wm.sw != w || _wm.sh != h);

        _wm.sw = w;
        _wm.sh = h;


        Debug("(w: %d, h: %d)", w, h);
        if(updategeom() || dirty)
        {
            const u32 geom[] = { _wm.sw, _wm.sh };
            const u32 len = LENGTH(geom);

            XCBChangeProperty(_wm.dpy, _wm.root,
                netatom[NetDesktopGeometry], XCB_ATOM_CARDINAL,
                32, XCBPropModeReplace,
                geom, len
            );
            updatedesktopworkarea();
            arrangemons();
            sync = 1;
        }
    }
    else if(overrideredirect)
    {   /* Who Cares? */
    }
    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
createnotify(XCBEvent *event)
{
    XCBCreateNotifyEvent *ev    = &event->xcreatewindow;
    const u8 overrideredirect   = ev->override_redirect;
    const XCBWindow win         = ev->window;
    const XCBWindow parentwin   = ev->parent;
    const i16 x                 = ev->x;
    const i16 y                 = ev->y;
    const u16 w                 = ev->width;
    const u16 h                 = ev->height;
    const u16 bw                = ev->border_width;


    (void)overrideredirect;
    (void)win;
    (void)parentwin;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)bw;
}

void
destroynotify(XCBEvent *event)
{
    XCBDestroyNotifyEvent *ev   = &event->xdestroywindow;
    const XCBWindow win         = ev->window;
    const XCBWindow eventwin    = ev->event;        /* The Event win is the window that sent the message */

    /* prevent client spoofing destroy events since spec doesnt require handling on these, and its wierd */
    if(unlikely(XCB_EVENT_SENT(event)))
    {   return;
    }

    (void)eventwin;

    u8 sync = 0;

    Client *c = wintoclient(win);

    if(c)
    {
        u32 sticky = ISSTICKY(c);
        Desktop *desk = c->desktop;

        unmanage(c, 1);

        /* if desktop was selected re arrange (no need to waste resources if not visbile) */
        if(desk->mon->desksel == desk || sticky)
        {   arrange(desk);
        }
        /* unused due to race conditions */
        /* PropListen(_wm.dpy, win, PropUnmanage); */
        sync = 1;
    }

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
gravitynotify(XCBEvent *event)
{
    XCBGravityNotifyEvent *ev   = &event->xgravity;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow win         = ev->window;
    const i16 x                 = ev->x;
    const i16 y                 = ev->y;

    (void)eventwin;
    (void)win;
    (void)x;
    (void)y;
    /* TODO? Maybe add Update Sizehints Not sure how this works and exactly. */
}

void
mapnotify(XCBEvent *event)
{
    XCBMapNotifyEvent *ev           = &event->xmap;
    const XCBWindow win             = ev->window;
    const XCBWindow eventwin        = ev->event;
    const uint8_t override_redirect = ev->override_redirect;

    (void)win;
    (void)eventwin;
    (void)override_redirect;
}

void
mappingnotify(XCBEvent *event)
{
    XCBMappingNotifyEvent *ev       = &event->xmapping;
    const XCBKeyCode first_keycode  = ev->first_keycode;
    const uint8_t count             = ev->count;
    const uint8_t request           = ev->request;

    (void)count;
    (void)first_keycode;

    XCBRefreshKeyboardMapping(_wm.syms, ev);
    /* update the mask */
    updatenumlockmask();

    if(request == XCB_MAPPING_KEYBOARD || request == XCB_MAPPING_MODIFIER)
    {   grabkeys();
    }
    else if(request == XCB_MAPPING_POINTER)
    {
    }
    XCBFlush(_wm.dpy);
}

void
unmapnotify(XCBEvent *event)
{
    XCBUnmapNotifyEvent *ev     = &event->xunmap;
    const XCBWindow eventwin    = ev->event;
    const XCBWindow win         = ev->window;
    const uint8_t isconfigure   = ev->from_configure;

    (void)eventwin;
    (void)isconfigure;

    u8 sync = 0;

    Client *c = wintoclient(win);

    /* The from_configure member is set to True if the event was generated as a result of a resizing of the window's parent when the window itself had a win_gravity of UnmapGravity.
     * https://xorg.freedesktop.org/archive/X11R7.6/doc/libX11/specs/libX11/libX11.html
     */
    if(isconfigure)
    {   Debug("[%d] was unmapped using UnmapGravity", win);
    }

    if(c)
    {
        u32 sticky = ISSTICKY(c);
        Desktop *desk = c->desktop;

        setmapstate(c, WMMapStateUnmapped);

        unmanage(c, 0);

        /* if desktop was selected re arrange (no need to waste resources if not visbile) */
        if(desk->mon->desksel == desk || sticky)
        {   arrange(desk);
        }
        /* unused due to race conditions */
        /* PropListen(_wm.dpy, win, PropUnmanage); */
        sync = 1;
    }

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
visibilitynotify(XCBEvent *event)
{
    XCBVisibilityNotifyEvent *ev= &event->xvisibility;
    const XCBWindow win         = ev->window;
    const u8 state              = ev->state;

    (void)win;

    switch(state)
    {
        case XCB_VISIBILITY_UNOBSCURED:
            Debug("Viewable [%u]", win);
            break;
        case XCB_VISIBILITY_FULLY_OBSCURED:
            Debug("Obscured [%u]", win);
            break;
        case XCB_VISIBILITY_PARTIALLY_OBSCURED:
            Debug("Visible. [%u]", win);
            break;
        default:
            Debug0("Invalid visiblity.");
            break;
    }
}

void
reparentnotify(XCBEvent *event)
{
    XCBReparentNotifyEvent *ev  = &event->xreparent;
    const XCBWindow parent      = ev->parent;
    const XCBWindow win         = ev->window;
    const XCBWindow eventwin    = ev->event;
    const i16 x                 = ev->x;
    const i16 y                 = ev->y;
    const u8 override_redirect  = ev->override_redirect;

    (void)parent;
    (void)win;
    (void)eventwin;
    (void)x;
    (void)y;
    (void)override_redirect;

    Debug0("Reparent notify shenanigans occuring");
}

void
colormapnotify(XCBEvent *event)
{
    XCBColormapNotifyEvent *ev  = &event->xcolormap;
    const XCBWindow win         = ev->window;
    const u8 state              = ev->state;
    const XCBColormap colormap  = ev->colormap;
    const u8 new                = ev->_new;

    (void)win;
    (void)state;
    (void)colormap;
    (void)new;
}

/* TODO */
void
clientmessage(XCBEvent *event)
{
    XCBClientMessageEvent *ev       = &event->xclient;
    const XCBWindow win             = ev->window;
    const XCBAtom atom              = ev->type;
    const u8 format                 = ev->format;
    const XCBClientMessageData data = ev->data;     /* union "same" as xlib data8 -> b[20] data16 -> s[10] data32 = l[5] */


    /* move resize */
    enum
    {
        _NET_WM_MOVERESIZE_SIZE_TOPLEFT,
        _NET_WM_MOVERESIZE_SIZE_TOP,
        _NET_WM_MOVERESIZE_SIZE_TOPRIGHT,
        _NET_WM_MOVERESIZE_SIZE_RIGHT,
        _NET_WM_MOVERESIZE_SIZE_BOTTOMRIGHT,
        _NET_WM_MOVERESIZE_SIZE_BOTTOM,
        _NET_WM_MOVERESIZE_SIZE_BOTTOMLEFT,
        _NET_WM_MOVERESIZE_SIZE_LEFT,
        _NET_WM_MOVERESIZE_MOVE,            /* movement only */
        _NET_WM_MOVERESIZE_SIZE_KEYBOARD,   /* size via keyboard */
        _NET_WM_MOVERESIZE_MOVE_KEYBOARD,   /* move via keyboard */
        _NET_WM_MOVERESIZE_CANCEL,          /* cancel operation */
    };

    /* https://specifications.freedesktop.org/wm/latest/ar01s03.html _NET_ACTIVE_WINDOW, _NET_RESTACK_WINDOW*/
    /* this is apparently is the fucking source indication 2 years god damn later. */
    enum { SOURCE_UNSPECIFIED = 0, SOURCE_APPLICATION = 1, SOURCE_PAGER = 2, };


    /* These cover most of the important message's */
    /*
     * _NET_NUMBER_OF_DESKTOPS
     * _NET_DESKTOP_GEOMETRY
     * _NET_DESKTOP_VIEWPORT
     * _NET_CURRENT_DESKTOP
     * _NET_ACTIVE_WINDO
     * _NET_SHOWING_DESKTOP
     * _NET_CLOSE_WINDOW
     * _NET_MOVERESIZE_WINDOW
     * _NET_WM_MOVERESIZE
     * _NET_RESTACK_WINDOW
     * _NET_REQUEST_FRAME_EXTENTS
     * _NET_WM_DESKTOP
     *
     *
     * _NET_WM_STATE
     * _NET_WM_WINDOW_TYPE
     *
     *
     * _NET_WM_FULLSCREEN_MONITORS
     *
     * subtypes:
     *
     * WM_PROTOCOLS:
     *      data.l[0]       _NET_WM_PING
     *      data.l[0]       _NET_WM_SYNC_REQUEST
     */

    if(format != 32)
    {   return;
    }

    const u32 l0 = data.data32[0];
    const u32 l1 = data.data32[1];
    const u32 l2 = data.data32[2];
    const u32 l3 = data.data32[3];
    const u32 l4 = data.data32[4];

    u8 sync = 0;
    Client *c = NULL;

    /* unmapped clients may send this message */
    if(atom == netatom[NetRequestFrameExtents])
    {
        /* TODO Implement getframeextents() macro.
         * See comment on top setshowdecor().
         */
        const u32 _data[4] = { 0, 0, 0, 0 };

        XCBChangeProperty(_wm.dpy, win, netatom[NetWMFrameExtents], XCB_ATOM_CARDINAL, 32, XCBPropModeReplace, (unsigned char *)_data, 4);

        sync = 1;
    }
    /* https://specifications.freedesktop.org/wm/latest/ar01s06.html */
    else if (atom == wmatom[WMProtocols])
    {
        XCBAtom atom2 = l0;
        XCBTimestamp timestamp = l1;

        (void)timestamp;

        /* we dont handle _NET_WM_PING in this version */
        if(atom2 == netatom[NetWMPing])
        {   (void)0;
        }
        /* we dont handle _NET_WM_SYNC_REQUEST in this version */
        else if(atom2 == netatom[NetWMSyncRequest])
        {   (void)0;
        }
    }
    else if (atom == netatom[NetNumberOfDesktops])
    {   /* ignore */
    }
    else if (atom == netatom[NetDesktopGeometry])
    {   /* ignore */
    }
    else if (atom == netatom[NetDesktopViewport])
    {   /* ignore */
    }
    else if (atom == netatom[NetShowingDesktop])
    {   /* TODO
         * Prob just reserve a desktop and just warp to it/warp back. (of course with no clients.)
         */
    }
    else if (atom == netatom[NetCurrentDesktop])
    {
        u32 desktop = l0;
        XCBTimestamp timestamp = l1;

        (void)timestamp;

        if(checksticky(desktop))
        {   DebugWarn("Attempted to switch using sticky desktop protocol, ignoring...");
        }
        else if(desktop > UINT16_MAX)
        {
            STATIC_ASSERT(FIELD_SIZEOF(Desktop, num), DESKTOP_NUM_MUST_BE_16_BITS);
        }
        else
        {
            Client *tmpc = wintoclient(win);
            Monitor *tmpm = tmpc ? tmpc->desktop->mon : wintomon(win);

            if(tmpm != _wm.selmon)
            {   DebugLog("Attempted to switch desktops on a non-selected monitor.");
            }

            if(tmpm)
            {
                desktop = MIN(desktop, UINT16_MAX);

                Desktop *prev = tmpm->desksel;

                setdesktopseli(tmpm, desktop);

                if(tmpm == _wm.selmon && prev != tmpm->desksel)
                {   focus(tmpm->desksel->sel);
                }

                sync = 1;
            }
        }
    }
    else if(atom == netatom[NetMoveResize])
    {
        const int netwmstate = l2;
        /* some apps decided that they wanna be funny and fuck things up so this check prevents that */
        const u32 button = CLEANBUTTONMASK(l3);

        /* TODO */
        switch(netwmstate)
        {
            case _NET_WM_MOVERESIZE_SIZE_TOPLEFT:
            case _NET_WM_MOVERESIZE_SIZE_TOP:
            case _NET_WM_MOVERESIZE_SIZE_TOPRIGHT:
            case _NET_WM_MOVERESIZE_SIZE_RIGHT:
            case _NET_WM_MOVERESIZE_SIZE_BOTTOMRIGHT:
            case _NET_WM_MOVERESIZE_SIZE_BOTTOM:
            case _NET_WM_MOVERESIZE_SIZE_BOTTOMLEFT:
            case _NET_WM_MOVERESIZE_SIZE_LEFT:
                ResizeWindow(win, button, false);
                break;
            case _NET_WM_MOVERESIZE_MOVE:
                DragWindow(win, button);
                break;
            case _NET_WM_MOVERESIZE_SIZE_KEYBOARD:
                /* TODO */
                break;
            case _NET_WM_MOVERESIZE_MOVE_KEYBOARD:
                /* TODO */
                break;
            /* Not sure where the race condition occurs?? */
            case _NET_WM_MOVERESIZE_CANCEL:
                /* unused */
                break;
        }
        sync = 1;
    }
    else if(atom == netatom[NetMoveResizeWindow])
    {
        c = wintoclient(win);

        if(!c)
        {   return;
        }

        Debug0("NetMoveResizeWindow 'ed");
        /* specified as low 8 bits:
            * https://specifications.freedesktop.org/wm-spec/latest/ar01s04.html
            */
        const u8 GRAVITY_MASK = (1 << 8) - 1;
        const i32 x = l1;
        const i32 y = l2;
        const i32 w = l3;
        const i32 h = l4;
        const u16 __NET_WM_MOVE_WINDOW_X = 1 << 8;
        const u16 __NET_WM_MOVE_WINDOW_Y = 1 << 9;
        const u16 __NET_WM_MOVE_WINDOW_WIDTH = 1 << 10;
        const u16 __NET_WM_MOVE_WINDOW_HEIGHT = 1 << 11;

        /* idk make simpler or smt */
        const u16 __NET_WM_MOVE_WINDOW_SOURCE_MASK = (1 << 12) |
                                                        (1 << 13) |
                                                        (1 << 14) |
                                                        (1 << 15);
        enum XCBBitGravity gravity = l0 & GRAVITY_MASK;

        const u32 __SHIFT_SOURCE_TO_UINT8_MAX_BITS = 12;

        const u32 FLAG_BITS = __NET_WM_MOVE_WINDOW_X     |
                                __NET_WM_MOVE_WINDOW_Y     |
                                __NET_WM_MOVE_WINDOW_WIDTH |
                                __NET_WM_MOVE_WINDOW_HEIGHT;
        const u32 flags = l0 & FLAG_BITS;
        const u8 source = (l0 & __NET_WM_MOVE_WINDOW_SOURCE_MASK) >> __SHIFT_SOURCE_TO_UINT8_MAX_BITS;

        /* Ignore the source, as the spec doesn't specify what to do with it */
        (void)source;

        u32 tmpgravity = c->gravity;

        if(gravity == XCBNone)
        {   gravity = c->gravity;
        }
        else if(gravity > XCBStaticGravity)
        {
            gravity = XCBStaticGravity;
            DebugLog("Gravity exceeds XCBStaticGravity, clamping to XCBStaticGravity");
        }

        if(c->gravity != gravity)
        {   c->gravity = gravity;
        }

        u32 mask = 0;

        if(flags & __NET_WM_MOVE_WINDOW_X)
        {   mask |= XCB_CONFIG_WINDOW_X;
        }

        if(flags & __NET_WM_MOVE_WINDOW_Y)
        {   mask |= XCB_CONFIG_WINDOW_Y;
        }

        if(flags & __NET_WM_MOVE_WINDOW_WIDTH)
        {   mask |= XCB_CONFIG_WINDOW_WIDTH;
        }

        if(flags & __NET_WM_MOVE_WINDOW_HEIGHT)
        {   mask |= XCB_CONFIG_WINDOW_HEIGHT;
        }

        XCBEvent _ev;

        memset(&_ev, 0, sizeof(_ev));

        XCBConfigureRequestEvent *gev = &_ev.xconfigurerequest;

        enum { MIN_X11_REQUIRED = 1 };

        gev->x = MAX(INT16_MIN, MIN(x, INT16_MAX));
        gev->y = MAX(INT16_MIN, MIN(y, INT16_MAX));
        gev->width = MAX(MIN_X11_REQUIRED, MIN(w, UINT16_MAX));
        gev->height = MAX(MIN_X11_REQUIRED, MIN(h, UINT16_MAX));
        gev->window = c->win;
        gev->value_mask = mask;
        gev->response_type = XCB_CONFIGURE_REQUEST;
        /* Should automatically flush. */
        configurerequest(&_ev);
        /* revert back to old gravity. */
        c->gravity = tmpgravity;
    }
    /* if the atom we got is a client message for a window we manage, get the client */
    else
    {   c = wintoclient(win);
    }

    if(c)
    {
        /* long data is often used and anything else is just padding */
        /* ICCCM */
        if(atom == wmatom[WMChangeState])
        {
            /* Ok, barely any sensible app does this that isnt something like wine, so yeah basic handling */

            const enum XCBWMWindowState state = l0;

            if(likely(state == XCB_WINDOW_ICONIC_STATE))
            {
                u32 wasvisible = ISVISIBLE(c);

                /* TODO: Tehcnically mon could be null but no code currently does this  */
                (void)ASSERT(c->desktop->mon);

                const bool wassel = (_wm.selmon == c->desktop->mon) && ISSELECTED(c);

                if(!ISMAPICONIC(c))
                {
                    setwtypemapiconic(c, 1);
                    sync = 1;
                }

                u32 visible = ISVISIBLE(c);

                /* arrange if needed, else hide if needed */
                if(wasvisible != visible)
                {
                    showhide(c);

                    if(wassel && !visible)
                    {   focus(NULL);
                    }

                    arrange(c->desktop);

                    sync = 1;
                }
            }
            else
            {   DebugWarn("Invalid WM_CHANGE_STATE state: %u", state);
            }
        }
        /* NET_WM */
        else if(atom == netatom[NetWMState])
        {
            enum { WM_STATE_REMOVE = 0, WM_STATE_ADD = 1, WM_STATE_TOGGLE = 2, WM_STATE_LAST };

            const u32 action = l0;
            const XCBAtom prop1 = l1;
            const XCBAtom prop2 = l2;
            const u32 source = l3;

            /* spec says nothing about the source, so we just ignore it */
            (void)source;

            if(likely(action < WM_STATE_LAST))
            {
                /* updatewindowstate automatically ignores XCBNone on 0'ed atoms */

                updatewindowstate(c, prop1, action);

                if(prop1 != prop2)
                {   updatewindowstate(c, prop2, action);
                }

                /* only sync if we actually changed something or if something should have changed */
                if(prop1 || prop2)
                {
                    showhide(c);
                    arrange(c->desktop);
                    sync = 1;
                }
            }
            else
            {   DebugWarn("Invalid _NET_WM_STATE action: %d", action);
            }
        }
        else if(atom == netatom[NetActiveWindow])
        {
            u32 source = l0;
            XCBTimestamp timestamp = l1;
            XCBWindow requestor = l2;

            bool swtch = false;
            u32 isimportant = 0;

            Client *tmpc = wintoclient(requestor);

            (void)timestamp;

            /* is the requestor important? */
            if(tmpc)
            {   isimportant = ISDESKTOP(tmpc) || ISDOCK(tmpc) || ISNOTIFICATION(tmpc);
            }

            /* is the client important? */
            if(c)
            {   isimportant |= ISDESKTOP(c) || ISDOCK(c) || ISNOTIFICATION(c);
            }

            /* if its a pager its probably important enough to switch */
            if(source == SOURCE_PAGER || isimportant)
            {
                /* TODO: some clients may spoof this */
                swtch = true;
            }
            else
            {
                /* TODO: Allow all monitors to be able toswtich focus */

                Client *sel = _wm.selmon->desksel->sel;

                /* if the globally selected client is the requestor the most probably user clicked someting */
                if(sel && (tmpc == sel || c == sel))
                {   swtch = true;
                }
            }


            if(swtch)
            {
                if(c)
                {
                    Desktop *desk = _wm.selmon->desksel;

                    /* UNITY STRIKES AGAIN HOLY SHIT
                     * some apps may request to be raised and focused at the same time
                     * which wil cause the main ap to be focused again which will stop focusing
                     * the sub window which will never focus the intended window..
                     * WHY THE FUCK DO PEOPLE DESIGN APPS LIKE THIS?????????????
                     * See Unity > Add Component > Click on text box
                     */
                    if(source == SOURCE_APPLICATION && desk && desk->sel == c && ISFOCUSED(c) && !NEVERFOCUS(c))
                    {   raisefocus(c);
                    }
                    else
                    {   focus(c);
                    }

                    arrange(c->desktop);
                    DebugLog("Accepted _NET_ACTIVE_WINDOW request from #Previous[%u] #Active[%u] (source: %u) (important: %s)", requestor, c->win, source, isimportant ? "true" : "false");
                }
            }
            else
            {
                char *srcstr = "SOURCE_UNSPECIFIED";

                switch(source)
                {
                    case SOURCE_APPLICATION:    srcstr = "SOURCE_APPLICATION";  break;
                    case SOURCE_PAGER:          srcstr = "SOURCE_PAGER";        break;
                }

                DebugLog("Denied _NET_ACTIVE_WINDOW request from (Previous: %u) (Active: %u) (source: %s)", requestor, c ? c->win : 0, srcstr);

                if(c)
                {   seturgent(c, 1);
                }
            }

            sync = 1;
        }
        else if(atom == netatom[NetCloseWindow])
        {
            XCBTimestamp timestamp = l0;
            u8 source = l1;

            (void)timestamp;

            /* spec doesnt asay anything about non-pagers -\(0-0)/- */
            if(source != SOURCE_PAGER)
            {   DebugWarn("Non pager source requested _NET_CLOSE_WINDOW");
            }

            killclient(c, Graceful);
            sync = 1;
        }
        else if(atom == netatom[NetRestackWindow])
        {
            /* "and therefore the Window Manager should always obey it. "
             * Doesnt seem very safe.
             */
            u8 source = l0;
            XCBWindow sibling = l1;
            u8 stack_mode = l2;

            /* TODO: I think we should make a label to goto out this but this function is already a mess */
            if(l2 > XCB_STACK_MODE_OPPOSITE)
            {
                stack_mode = XCB_STACK_MODE_OPPOSITE;
                DebugWarn("Invalid stack mode requested in _NET_RESTACK_WINDOW");
            }

            /* restacking isnt a problem so just warn cause we dont care who sends it */
            if(source != SOURCE_PAGER)
            {   DebugWarn("Non pager source requested _NET_RESTACK_WINDOW");
            }

            XCBEvent gev;
            memset(&gev, 0, sizeof(gev));
            XCBConfigureRequestEvent *config = &gev.xconfigurerequest;

            config->response_type = XCB_CONFIGURE_REQUEST;
            config->sequence = XCBNone;
            config->window = c->win;
            config->sibling = sibling;

            config->value_mask = XCB_CONFIG_WINDOW_STACK_MODE;
            config->stack_mode = stack_mode;

            if(sibling != XCBNone)
            {   config->value_mask |= XCB_CONFIG_WINDOW_SIBLING;
            }

            configurerequest(&gev);
            sync = 1;
        }
        else if (atom == netatom[NetWMDesktop])
        {
            u8 source = l1;

            /* only affects client so we dont care since no other client is affected */
            (void)source;

            /* refer: https://specifications.freedesktop.org/wm-spec/latest/ _NET_WM_DESKTOP */
            if(checksticky(l0))
            {
                setsticky(c, 1);
                showhide(c);
                arrange(c->desktop);
                sync = 1;
            }
            else if((!ISDESKTOP(c) && !ISBAR(c)) && l0 <= UINT16_MAX)
            {
                u32 target = l0;
                Monitor *m = c->desktop->mon;

                if(m)
                {
                    Desktop *old = c->desktop;
                    Desktop *desk = desktopnumindextodesktop(m, target);

                    if(desk)
                    {
                        /* technically mon can be null in theroy */
                        (void)ASSERT(c->desktop->mon);

                        const u32 wasfocused = (_wm.selmon == c->desktop->mon) && ISFOCUSED(c);

                        /* prevent focus/stack breaking if its already there */
                        if(old != desk)
                        {   ActionSendToDesktop(c, desk, true);
                        }
                        else
                        {   setsticky(c, 0);
                        }

                        showhide(c);

                        if(old != desk)
                        {   arrange(old);
                        }

                        arrange(desk);

                        if(wasfocused && !ISVISIBLE(c))
                        {   focus(NULL);
                        }

                        sync = 1;
                    }
                    else
                    {   Debug0("Desktop was not in range defaulting to no desktop change.");
                    }
                }
            }
        }
        else if (atom == netatom[NetWMFullscreenMonitors])
        {   /* TODO */
        }
    }

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
propertynotify(XCBEvent *event)
{
    XCBPropertyNotifyEvent *ev  = &event->xproperty;
    const XCBAtom atom          = ev->atom;
    const XCBWindow win         = ev->window;
    const XCBTimestamp tim      = ev->time;
    const u16 state             = ev->state;

    (void)tim;

    _wm.lastservertime = tim;

    enum PropertyType type = PropNone;

    switch(atom)
    {
        case XCB_ATOM_WM_TRANSIENT_FOR:
            type = PropTransient;
            break;
        case XCB_ATOM_WM_HINTS:
            type = PropWMHints;
            break;
        case XCB_ATOM_WM_NORMAL_HINTS:
            type = PropSizeHints;
            break;
        case XCB_ATOM_WM_NAME:
            type = PropWMName;
            break;
        case XCB_ATOM_WM_ICON_NAME:
            /* ignore */
            return;
        case XCB_ATOM_WM_CLASS:
            type = PropWMClass;
            DebugWarn("Broken window requesting WM CLASS after leaving withdrawn state.");
            break;
        case XCB_ATOM_WM_CLIENT_MACHINE:
            /* ignore */
            return;
        default:
            /* other atoms */
            if(atom == motifatom)
            {   type = PropMotifHints;
            }
            else if(atom == netatom[NetWMName])
            {   type = PropNetWMName;
            }
            else if(atom == netatom[NetWMWindowType])
            {   type = PropWindowType;
            }
            /* A Client wishing to change the state of a window MUST send a _NET_WM_STATE client message to the root window
             *(MUST keep this property updated to reflect the current state of the window.
             */
            else if(atom == netatom[NetWMState])
            {
                /* type = PropWindowState; */
                return;
            }
            else if(atom == wmatom[WMProtocols])
            {   type = PropWMProtocol;
            }
            else if(atom == netatom[NetWMStrut])
            {   type = PropStrut;
            }
            /* bug, this needs to also detect on atom delete, but for now since we dont use much it doesnt matter.. */
            else if(atom == netatom[NetWMStrutPartial])
            {   type = PropStrutp;
            }
            else if(atom == netatom[NetWMPid])
            {   type = PropPid;
            }
            else if(atom == netatom[NetWMIcon])
            {   type = PropIcon;
            }
            else
            {
                /* not found return */
                return;
            }
    }
    /* encase we fuck up later down the line */
    if(type == PropNone || type >= PropLAST)
    {
        Debug0("Prop is invalid FIXME");
        return;
    }

    PropListen(_wm.dpy, win, type);
}

void
selectionclear(XCBEvent *event)
{
    XCBSelectionClearEvent *ev  = &event->xselectionclear;
    const XCBWindow owner       = ev->owner;
    const XCBAtom selection     = ev->selection;
    const XCBTimestamp tim      = ev->time;

    (void)owner;
    (void)selection;

    _wm.lastservertime = tim;

    /* ignore clients using XCBSendEvent() */
    if(unlikely(XCB_EVENT_SENT(event)))
    {
        DebugWarn("A client attempted to send a falsified selection clear event");
        return;
    }

    if(selection != wmsnatom)
    {
        DebugLog("Selection was cleared for another screen");
        return;
    }

    if(owner != GET_WM_SN_WINDOW())
    {
        DebugLog("Selection was cleared for another screen");
        return;
    }

    _wm.restart = NoRestart;
    quit();
}

void
selectionnotify(XCBEvent *event)
{
    XCBSelectionNotifyEvent *ev     = &event->xselection;
    const XCBWindow requestor       = ev->requestor;
    const XCBAtom property          = ev->property;
    const XCBAtom target            = ev->target;
    const XCBAtom selection         = ev->selection;
    const XCBTimestamp tim          = ev->time;

    (void)requestor;
    (void)property;
    (void)target;
    (void)selection;

    _wm.lastservertime = tim;
}

static u8
convertwmsntarget(XCBWindow requestor, XCBAtom target, XCBAtom property)
{
    if(property == XCBNone)
    {   return 0;
    }

    if(target == versionatom)
    {
        enum { ICCCM_VERSION_MAJOR, ICCCM_VERSION_MINOR, VERSION_LAST };

        /* ICCCM hasnt changed since 1994 and is still 2.0 cause idk */
        const u32 ICCCM_MAJOR_SUPPORTED = 2;
        const u32 ICCCM_MINOR_SUPPORTED = 0;

        const u32 version[VERSION_LAST] =
        {
            [ICCCM_VERSION_MAJOR] = ICCCM_MAJOR_SUPPORTED,
            [ICCCM_VERSION_MINOR] = ICCCM_MINOR_SUPPORTED
        };

        XCBChangeProperty(
            _wm.dpy, requestor,
            property, XCB_ATOM_INTEGER,
            32, XCBPropModeReplace,
            version, VERSION_LAST
        );
    }
    else if(target == targetsatom)
    {
        const XCBAtom targets[] =
        {
            versionatom,
            targetsatom,
            timestampatom,
            multipleatom
        };

        XCBChangeProperty(
            _wm.dpy, requestor,
            property, XCB_ATOM_ATOM,
            32, XCBPropModeReplace,
            targets, LENGTH(targets)
        );
    }
    else if(target == timestampatom)
    {
        XCBChangeProperty(
            _wm.dpy, requestor,
            property, XCB_ATOM_INTEGER,
            32, XCBPropModeReplace,
            &wmsntime, 1
        );
    }
    else
    {   return 0;
    }

    return 1;
}

void
selectionrequest(XCBEvent *event)
{
    XCBSelectionRequestEvent *ev= &event->xselectionrequest;
    const XCBWindow owner       = ev->owner;
    const XCBWindow requestor   = ev->requestor;
    const XCBAtom property      = ev->property;
    const XCBAtom target        = ev->target;
    const XCBAtom selection     = ev->selection;
    const XCBTimestamp tim      = ev->time;

    _wm.lastservertime = tim;

    u8 sync = 0;

    if(owner != GET_WM_SN_WINDOW() || selection != wmsnatom)
    {   return;
    }

    XCBEvent gev;
    XCBSelectionNotifyEvent *sngev = &gev.xselection;

    memset(&gev, 0, sizeof(gev));

    sngev->response_type = XCB_SELECTION_NOTIFY;
    sngev->requestor = requestor;
    sngev->selection = selection;
    sngev->target = target;
    sngev->time = tim;
    sngev->property = XCBNone;

    if(tim != XCB_CURRENT_TIME && (u32)(tim - wmsntime) > INT32_MAX)
    {   goto NOTIFY;
    }

    if(target == multipleatom)
    {
        /* ICCCM says MULTIPLE requires properties to be contained in pairs */
        if(property == XCBNone)
        {   goto NOTIFY;
        }

        /* Do not let apps use arbitrarily large amounts of atoms */
        enum { MAX_ATOMS = 1024 * 4 };
        enum { PAIR1, PAIR2, PAIR_LAST };

        XCBCookie cookie = XCBGetWindowPropertyCookie(_wm.dpy, requestor, property, 0L, MAX_ATOMS, False, atompairatom);

        XCBWindowProperty *prop = XCBGetWindowPropertyReply(_wm.dpy, cookie);

        if(!prop)
        {   goto NOTIFY;
        }

        /* skip malformed requests */
        if(prop->type != atompairatom || prop->format != 32 ||
            prop->bytes_after != 0 || (prop->value_len % PAIR_LAST) != 0
        )
        {
            DebugWarn("Skipped malformed MULTIPLE request");
            free(prop);
            goto NOTIFY;
        }

        XCBAtom *pairs = XCBGetPropertyValue(prop);
        u32 len = 0;

        XCBGetPropertyValueLength(prop, sizeof(XCBAtom), &len);

        i64 i;

        for(i = 0; i < len; i += PAIR_LAST)
        {
            XCBAtom trgt = pairs[i + PAIR1];
            XCBAtom dest = pairs[i + PAIR2];

            if(dest == property || !convertwmsntarget(requestor, trgt, dest))
            {   pairs[i + PAIR2] = XCBNone;
            }
        }

        XCBChangeProperty(
            _wm.dpy, requestor,
            property, atompairatom,
            32, XCBPropModeReplace,
            pairs, len
        );

        sngev->property = property;
        free(prop);
    }
    /* handle normal selection requests */
    else
    {
        XCBAtom prop = property != XCBNone ? property : target;

        if(convertwmsntarget(requestor, target, prop))
        {   sngev->property = prop;
        }
    }

NOTIFY:
    /* technically we should use checked since this is semi important but ehhhh */
    XCBSendEvent(_wm.dpy, requestor, False, XCBNone, (const char *)&gev);

    sync = 1;

    if(sync)
    {   XCBFlush(_wm.dpy);
    }
}

void
genericevent(XCBEvent *event)
{
}

void
errorhandler(XCBEvent *event)
{   xerror(_wm.dpy, &event->xerror);
}
