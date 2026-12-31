#ifndef __WM__STACKING__H__
#define __WM__STACKING__H__

#include <stdint.h>

#include "util.h"

struct Desktop;
struct Monitor;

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

#define arrange(...) \
    arrange2((struct Desktop *[]){__VA_ARGS__}, sizeof((struct Desktop *[]){__VA_ARGS__}) / sizeof(struct Desktop *))

struct Client *startrstack(void);
struct Client *lastrstack(void);

struct Client *startgfocus(void);
struct Client *lastgfocus(void);

struct Client *prevrstack(struct Client *c);
struct Client *nextrstack(struct Client *c);

struct Client *prevgfocus(struct Client *c);
struct Client *nextgfocus(struct Client *c);

void detachrstack(struct Client *c);
void detachgfocus(struct Client *c);

void appendgfocus(struct Client *c);
void raisegfocus(struct Client *c);

void attachgfocusafter(struct Client *start, struct Client *after);
void attachgfocusbefore(struct Client *start, struct Client *before);

void arrange2(struct Desktop **desks, size_t count);
/* Arranges the windows in the specified desktop.
 *
 * NOTE: Does not restack windows.
 */
void arrangedesktop(struct Desktop *desk);

void arrangemon(struct Monitor *mon);
void arrangemons(void);

void restack(struct Desktop *desk);
void restackf(struct Desktop *desk);
/* Restacks a specific desktop.
 * If force is 1, the client will be restacked regardless of its current position.
 * If force is 0, the client will only be restacked if it is not already in the correct position.
 *
 * NOTE: using a value of force = 0 is UNSAFE and is a implementation detail
 */
void restackc(struct Desktop *desk, uint8_t force);
/* "Restacks" clients on from linked list no effect unless restack called*/
void reorder(struct Desktop *desk);


#endif
