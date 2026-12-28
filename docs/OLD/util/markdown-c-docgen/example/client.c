/* Small standalone example, not the current window manager code. */
#include <stddef.h>

typedef struct Client
{
    int focused;
} Client;

static Client *selected;

Client *
focusrealize(Client *c)
{
    return c ? c : selected;
}

void
focus(Client *c)
{
    Client *next = focusrealize(c);
    if(selected)
        selected->focused = 0;
    selected = next;
    if(selected)
        selected->focused = 1;
}

static int
isfocused(const Client *c)
{
    return c && c->focused;
}
