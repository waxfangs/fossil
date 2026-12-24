/* for the tests on a computer: buttons from a list.
 * SCRIPT lines: "seconds press <button number>", "seconds stick x y" (stick2: the right one), "seconds shot name", "seconds quit" */
static struct { double t; char what[12], a[40], b[20]; int done; } act[4000];
static int nact = -1; static double act0; static float ps_x, ps_y, ps_x2, ps_y2;
static void pretend_step(int shots)
{
    if (nact < 0) {
        nact = 0; act0 = T;
        FILE *f = fopen(getenv("SCRIPT"), "r");
        char l[200];
        while (f && nact < 4000 && fgets(l, sizeof(l), f)) if (sscanf(l, "%lf %11s %39s %19s", &act[nact].t, act[nact].what, act[nact].a, act[nact].b) >= 2) nact++;
        if (f) fclose(f);
    }
    for (int i = 0; i < nact; i++) {
        if (act[i].done || T - act0 < act[i].t) continue;
        if (!strcmp(act[i].what, "shot")) {
            if (!shots) continue;
            char p[100]; snprintf(p, sizeof(p), "%s.ppm", act[i].a);
            FILE *f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", SW, SH);
            for (int k = 0; k < SW * SH; k++) { fputc(screen[k] >> 16 & 255, f); fputc(screen[k] >> 8 & 255, f); fputc(screen[k] & 255, f); }
            fclose(f);
        } else if (shots) continue;
        else if (!strcmp(act[i].what, "quit")) stop = 1;
        else if (!strcmp(act[i].what, "stick")) { ps_x = (float)atof(act[i].a); ps_y = (float)atof(act[i].b); }
        else if (!strcmp(act[i].what, "stick2")) { ps_x2 = (float)atof(act[i].a); ps_y2 = (float)atof(act[i].b); }
        else if (!strcmp(act[i].what, "press")) {
            static const SDL_Keycode k[B_COUNT] = { SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_z, SDLK_x, SDLK_a, SDLK_s, SDLK_q, SDLK_w, SDLK_1, SDLK_2, SDLK_RETURN, SDLK_BACKSPACE, SDLK_m };
            SDL_Event e; memset(&e, 0, sizeof(e));
            e.type = SDL_KEYDOWN; e.key.keysym.sym = k[atoi(act[i].a)]; in_event(&e);
            e.type = SDL_KEYUP; in_event(&e);
        }
        act[i].done = 1;
    }
    SDL_Event e; memset(&e, 0, sizeof(e));
    e.type = SDL_CONTROLLERAXISMOTION; e.caxis.axis = SDL_CONTROLLER_AXIS_LEFTX; e.caxis.value = (Sint16)(ps_x * 32000); in_event(&e);
    e.caxis.axis = SDL_CONTROLLER_AXIS_LEFTY; e.caxis.value = (Sint16)(ps_y * 32000); in_event(&e);
    e.caxis.axis = SDL_CONTROLLER_AXIS_RIGHTX; e.caxis.value = (Sint16)(ps_x2 * 32000); in_event(&e);
    e.caxis.axis = SDL_CONTROLLER_AXIS_RIGHTY; e.caxis.value = (Sint16)(ps_y2 * 32000); in_event(&e);
}
static void pretend_buttons(void) { pretend_step(0); }
static void pretend_shots(void) { pretend_step(1); }
