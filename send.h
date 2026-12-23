/* FOSSIL - a small web page that hands the finished objects to a computer, iPad or phone on the same Wi-Fi.
 * From DROP, but it only gives: nothing can be sent to the Brick, and only the finished objects can be seen.
 * It's there only while the screen "Send it" is open, and only for who has the address with its five letters. */
#ifndef SEND_H
#define SEND_H
int  send_start(int id, const char *about);      /* the object to show first, and a line about it. 0: it can't */
void send_stop(void);                            /* cuts off what's still on its way */
const char *send_url(double now);                /* "" while there's no Wi-Fi; looks again every 2 s */
typedef struct {
    int seen;                                    /* someone opened the page */
    int busy; float part;                        /* a file is on its way, 0..1 */
    int sent; char last[40];                     /* how many got there, and the last one */
} SendState;
void send_state(SendState *s);
#endif
