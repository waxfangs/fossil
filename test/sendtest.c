/* only the Wi-Fi page, until it's stopped (test/sendtest.sh) */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../send.h"
static volatile sig_atomic_t stop;
static void on(int s) { (void)s; stop = 1; }
int main(int c, char **v)
{
    signal(SIGTERM, on); signal(SIGPIPE, SIG_IGN);
    if (!send_start(c > 1 ? atoi(v[1]) : 1, "61.8 x 35.9 x 65.8 mm")) return 1;
    printf("%s\n", send_url(100)); fflush(stdout);
    while (!stop) usleep(50000);
    SendState s; send_state(&s); send_stop();
    printf("seen %d, sent %d: %s\n", s.seen, s.sent, s.last);
    return 0;
}
