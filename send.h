/* FOSSIL - a small web page: the catalogue of everything kept, for a computer, iPad or phone on the same Wi-Fi.
 * From DROP, but it only gives: nothing can be sent to the Brick, and only the finished objects can be seen.
 * It remembers what was collected, so "Get the new ones" gives only the rest, in one zip.
 * It's there only while the screen "Send" is open, and only for who has the address with its five letters. */
#ifndef SEND_H
#define SEND_H
int  send_start(void);                           /* 0: it can't */
void send_front(int id);                         /* before send_start: this object comes first on the page, with a button of its own. 0: none */
void send_stop(void);                            /* cuts off what's still on its way */
const char *send_url(double now);                /* "" while there's no Wi-Fi; looks again every 2 s */
typedef struct {
    int seen;                                    /* someone opened the page */
    int busy; float part;                        /* a file is on its way, 0..1 */
    int sent;                                    /* how many objects got there since the screen opened */
    int all, fresh;                              /* how many there are, and how many weren't collected yet */
} SendState;
void send_state(SendState *s);
#endif
