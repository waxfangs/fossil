/* only the Wi-Fi page, until it's stopped (test/sendtest.sh) */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../send.h"
static volatile sig_atomic_t stop;
static void on(int s) { (void)s; stop = 1; }
int main(void)
{
    signal(SIGTERM, on); signal(SIGPIPE, SIG_IGN);
    if (getenv("FRONT")) send_front(atoi(getenv("FRONT")));
    if (!send_start()) return 1;
    printf("%s\n", send_url(100)); fflush(stdout);
    while (!stop) usleep(50000);
    SendState s; send_state(&s); send_stop();
    printf("seen %d, sent %d, %d of %d still new\n", s.seen, s.sent, s.fresh, s.all);
    return 0;
}
