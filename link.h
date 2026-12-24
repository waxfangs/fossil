/* FOSSIL - brings the songs to the norns over the home network, by itself (OSC over UDP, port 10111; from SPECIMEN).
 * It only looks for the norns while there's a song it doesn't have yet, and only the script fossil-voices answers.
 * songs-sent.txt: number and check number of every song that arrived. Without that file they're all sent once more.
 * norns.cfg can name the address ("address = 192.168.1.23") if the two don't find each other. */
#ifndef LINK_H
#define LINK_H
void link_start(void);                           /* its own quiet thread: nothing on the screen ever waits for it */
void link_look(void);                            /* there's a new song */
void link_stop(void);
#endif
