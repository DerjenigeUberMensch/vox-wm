#ifndef _WM_DESKTOP_H
#define _WM_DESKTOP_H

#include "client.h"
#include "settings.h"
#include "util.h"

/* layout(s) */
enum LayoutType
{
    Tiled, Floating, Monocle, Grid, LayoutTypeLAST
};

typedef struct Desktop Desktop;
typedef struct Layout Layout;
/* extern structs */
struct Monitor;

struct Desktop
{
    int16_t num;                /* The Desktop Number           */

    uint8_t layout;             /* The Layout Index             */
    uint8_t olayout;            /* The Previous Layout Index    */

    struct Monitor *mon;        /* Desktop Monitor              */
    Client *clients;            /* First Client in linked list  */
    Client *clast;              /* Last Client in linked list   */
    Client *stack;              /* Client Stack Order           */
    Client *slast;              /* Last Client in Stack         */
    Client *rstack;             /* restack Client order         */
    Client *rlast;              /* Last restack Client          */
    Client *focus;              /* Client Focus Order           */
    Client *flast;              /* Client Last Focus            */
    Client *sel;                /* Selected Client              */
    Desktop *next;              /* Next Client in linked list   */
    Desktop *prev;              /* Previous Client in list      */
};

struct Layout
{
    void (*arrange)(Desktop *);
};


/* quickly calculate arrange stuff */
void NonNull arrangeq(Desktop *desk);
/* quickly calculate (and force) arrange stuff */
void NonNull arrangeqc(Desktop *desk);
/* Arranges and restacks the windows in the specified desktop.
*/
void NonNull arrange(Desktop *desk);
/* Arranges the windows in the specified desktop.
 *
 * NOTE: Does not restack windows.
 */
void NonNull arrangedesktop(Desktop *desk);
/* Adds Client to support _NET_CLIENT_LIST.
*/
void NonNull attach(Client *c);
/* Adds Client to rendering stack order in desktop linked list.
*/
void NonNull attachstack(Client *c);
/* Adds Client to previous rendering stack order.
 */
void NonNull attachrestack(Client *c);
/* Adds Client to focus linked list.
 */
void NonNull attachfocus(Client *c);
/* Adds Client to focus linked list after specified "start" Client */
void NonNull attachfocusafter(Client *start, Client *after);
/* Adds Client to focus linked list before specified "start" Client */
void NonNull attachfocusbefore(Client *start, Client *after);
/* Removes Client from clients desktop linked list.
*/
void detach(Client *c);
/* Removes all connections from clients desktop linked list
 * Analagous to detachstack(c) and detach(c);
*/
void detachcompletely(Client *c);
/* Removes Client from desktop rendering stack order.
*/
void detachstack(Client *c);
/* Removes Client from previous restack order. (rstack);
 */
void detachrestack(Client *c);
/* Frees desktop and allocated desktop properties.
*/
void NonNull cleanupdesktop(Desktop *desk);
/* Allocates a desktop and desktop properties with all data set to 0 or to the adress of any newly allocated data.
 * RETURN: Desktop * on Success.
 * RETURN: NULL on Failure.
 */
Desktop *createdesktop(void);
/* Sets the "floating" layout for the specified desktop.
 * Floating -> Windows overlap each other AKA default win10 window behaviour.
 */
void NonNull floating(Desktop *desk);
/* Sets the "grid" layout for the specified desktop.
 * grid -> windows are sorted in a grid like formation, like those ones in hacker movies.
 */
void NonNull grid(Desktop *desk);
/* Sets the "monocle" layout for the specified desktop.
 * monocle -> Windows are maximized to the screen avaible area,
 * while floating windows are always raised above all others.
 */
void NonNull monocle(Desktop *desk);
/* Returns the next Desktop avaible.
 * RETURN: Desktop* on Success.
 * RETURN: NULL on Failure.
 */
Desktop *FuncNullable nextdesktop(Desktop *desktop);
/* Returns the previous desktop avaible.
 * RETURN: Desktop * on Success.
 * RETURN: NULL on Failure.
 */
Desktop *FuncNullable prevdesktop(Desktop *desk);
/* Raises a client to the top of the stack */
void NonNull raisefocus(Client *c);
/* Reorders(restacks) clients in current desk->stack */
void NonNull restack(Desktop *desk);
/* Restacks a specific desktop.
 * If force is 1, the client will be restacked regardless of its current position.
 * If force is 0, the client will only be restacked if it is not already in the correct position.
 *
 * NOTE: using a value of force = 0 is UNSAFE and is a implementation detail
 */
void NonNull restackc(Desktop *desk, uint8_t force);
/* "Restacks" clients on from linked list no effect unless restack called*/
void NonNull reorder(Desktop *desk);
/* Sets the desktops layouts, (not automatic arrange must be called after to apply changes.) */
void NonNull setdesktoplayout(Desktop *desk, uint8_t layout);
/*      reference point is c1.
 *      so if c1 has higher priority return 1.
 *      RETURN: 1 on higher priority.
 *      RETURN: 0 on lesser priority.
 */
int NonNullAll stackpriority(Client *c1, Client *c2);
/* Sets the "Tiled" layout for the specified desktop.
 * Tiled -> Windows tile in a grid like patter where there is 1 Big window to the left,
 *          and "stacking" on top of each other smaller windows on the right.
 */
void NonNull tile(Desktop *desk);
/* Updates the XServer to the Current destop */
void updatedesktop(void);
/* Updates the desktop names if they have changed */
void updatedesktopnames(void);
/* Updates the current desktop count AKA how many desktops we got to the XServer */
void updatedesktopnum(void);
/* Updates the desktop viewport for windows */
void updatedesktopviewport(void);
/* Updates the workarea for desktop(s) */
void updatedesktopworkarea(void);
/* Updates focus order when before reorder() */
void NonNull updatestackpriorityfocus(Desktop *desk);

static const Layout layouts[LayoutTypeLAST] =
{
    /* Name             arrange     */
    [Tiled]     = {     tile        },
    [Floating]  = {     floating    },
    [Monocle]   = {     monocle     },
    [Grid]      = {     grid        },
};

#endif
