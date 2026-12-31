#include <xcb/xproto.h>
#include <string.h>

#include "XCB-TRL/xcb_trl.h"
#include "client.h"
#include "decorations.h"
#include "monitor.h"
#include "desktop.h"
#include "bar.h"
#include "main.h"
#include "floating.h"
#include "util.h"
#include "stacking.h"

extern WM _wm;
extern UserSettings _cfg;
extern XCBAtom netatom[];

static void detachfocus(Client *c);

/* Macro helper */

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
    attachgfocusafter(start, after);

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
    attachgfocusbefore(start, after);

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
}

void
detachstack(Client *c)
{
    __detach_helper(stack, Client, c, c->desktop->stack, snext, sprev, c->desktop->slast);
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

    if(ISOVERRIDEREDIRECT(c))
    {   return;
    }

    raisegfocus(c);

    if(desk->focus == c)
    {   return;
    }

    Client *sel = desk->sel;

    detachfocus(c);
    attachfocus(c);

    desk->sel = sel;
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

    /* TODO:
     * Apparntly our method of doing things was correct but EWMH says that we should set to all avialable space
     * So lets just set to root and the entire root window to not deal with this bs.
     */
    data[x] = 0;
    data[y] = 0;
    data[w] = _wm.sw;
    data[h] = _wm.sh;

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
