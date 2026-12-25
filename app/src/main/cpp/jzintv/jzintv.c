/*
 * ============================================================================
 *  Title:    MAIN
 *  Author:   J. Zbiciak
 * ============================================================================
 *  Main Simulator Driver File
 * ============================================================================
 *  This doesn't do much yet.  :-)
 * ============================================================================
 */

#include "config.h"

#include <signal.h>
#include "plat/plat.h"
#include "lzoe/lzoe.h"
#include "file/file.h"
#include "periph/periph.h"
#include "cp1600/cp1600.h"
#include "mem/mem.h"
#include "ecs/ecs.h"
#include "icart/icart.h"
#include "bincfg/bincfg.h"
#include "bincfg/legacy.h"
#include "pads/pads.h"
#include "pads/pads_cgc.h"
#include "pads/pads_intv2pc.h"
#include "avi/avi.h"
#include "misc/file_crc32.h"
#include "gfx/gfx.h"
#include "gfx/palette.h"
#include "snd/snd.h"
#include "ay8910/ay8910.h"
#include "demo/demo.h"
#include "stic/stic.h"
#include "speed/speed.h"
#include "debug/debug_.h"
#include "debug/debug_if.h"
#include "event/event.h"
#include "ivoice/ivoice.h"
#include "jlp/jlp.h"
#include "fujinet/fujinet.h"
#include "locutus/locutus_adapt.h"
#include "cheat/cheat.h"
#include "cfg/mapping.h"
#include "cfg/cfg.h"

cfg_t intv;

double elapsed(const bool);
int  save_state(int);
void load_dump(int);
static void fake_osd(uint8_t*, uint32_t);
static void autosave(void);
static void resume_autosave(void);

/* jzIntvImGui: the app goes in background on Android (Home, another app):   */
/* the state is saved in a file of its own before SDL stops this thread, so  */
/* the game can be resumed if Android closes the app meanwhile.  The app     */
/* requests it (jzintv_request_autosave), event_sdl.c leaves the SDL events  */
/* in the queue until it is done (SDL stops the thread only after reading    */
/* SDL_APP_DIDENTERBACKGROUND), the main loop saves and tells the app.       */
/* jzintvimgui_resume_state: written by the app before a start, 1 = load     */
/* that file and delete it (the game Android closed is resumed), after      */
/* RESUME_AFTER_CYCLES of emulated time, as a LOAD during the game: at the  */
/* start the CPU has a pending reset (it jumps to $1000 at its first        */
/* instruction, after a load) and load_dump() moves the times of the saved  */
/* machine onto the current one (at time 0 the past ones would go below 0). */
#define SAVESTATE_AUTO (2)  /* save_state() / load_dump(): <crc>.auto.sav    */
#define RESUME_AFTER_CYCLES (30 * 14934)    /* half a second (30 frames)    */
int jzintvimgui_resume_state = 0;
static int autosave_requested = 0;
extern void autosave_written(const char *path);   /* the app               */

void jzintv_request_autosave(void) { autosave_requested = 1; }
int  jzintv_autosave_pending(void) { return autosave_requested; }

/* jzIntvImGui: the pause.  The app asks for it on or off (on-screen PAUSE,  */
/* configuration mode of the on-screen controls) and is told every time the  */
/* pause really changes here, whatever asked for it (also an input of the    */
/* map bound to PAUSE, or a COMBO, that never go through the app).  Before   */
/* (until 3.0.0) the app sent the input bound to PAUSE, a toggle, and kept   */
/* its own state: after a pause from the map the two were opposite (the     */
/* configuration mode resumed the game it should pause, and paused it again  */
/* at its end).                                                              */
extern void jzintvimgui_pause_changed(int paused);  /* the app              */
extern void jzintvimgui_onscreen_action(uint32_t actions); /* 3.0.3, the app */
extern int jzintvimgui_turbo;                      /* 3.0.6, below         */
static void set_turbo(bool on);
extern void jzintvimgui_stderr_capture(int on);     /* the app (main.cpp)  */
void jzintvimgui_request_pause(int on) { intv.do_pause = on ? PAUSE_ON : PAUSE_OFF; }

/*
 * ============================================================================
 *  RELEASE      -- Program name / release
 * ============================================================================
 */
/* jzIntvImGui: title of the window of the game, written by the app before every start ("" = the one of jzintv) */
char jzintvimgui_window_title[128] = "";
/* jzIntvImGui 3.0.1: the screen (SDL display) of the window of the app, written by the app (desktop) before a game: the
   window of the game opens there (gfx_sdl2.c). -1 = not known (a game from the command line, Android, Switch) */
int jzintvimgui_window_display = -1;

static char * release(void)
{
    static char buf[32];

    /* jzIntvImGui: the embedded jzintv (20200822 with our changes) */
    snprintf(buf, 32, "%s", "20200822-mod");

    return buf;
}

#if 1
/*
 * ============================================================================
 *  CART_NAME    -- Look for a game name in a cartridge image.
 * ============================================================================
 */
static const char * cart_name(void)
{
    static char *name_buf = NULL;
    static size_t name_buf_alloc = 0;
    const size_t max_header_name_len = 64;
    uint16_t title_addr, lo, hi, ch;
    int year = 0;
    int ps;
    size_t i = 0;
    const char *base_name;
    char *s1, *s2;

    if (name_buf)
        name_buf[0] = 0;

    if ((base_name = intv.cart_name) != NULL)
    {
        i = 0;
        year = intv.cart_year;
        goto got_name;
    }

    if ((base_name = strrchr(intv.fn_game, '/')) == NULL &&
        (base_name = strrchr(intv.fn_game, '\\')) == NULL)
        base_name = intv.fn_game;
    else
        base_name++;

    periph_t *const intv_periph = AS_PERIPH(intv.intv);

    lo = periph_peek(intv_periph, intv_periph, 0x500A, ~0U);
    hi = periph_peek(intv_periph, intv_periph, 0x500B, ~0U);

    if ((lo | hi) & 0xFF00)
        goto got_name;

    title_addr = ((hi << 8) | lo);

    year = 1900 + (int)periph_peek(intv_periph, intv_periph, title_addr, ~0U);

    if (year < 1977 || year > 2050)
        goto got_name;

    for (i = 0; i != max_header_name_len; i++)
    {
        ch = periph_peek(intv_periph, intv_periph,
                         title_addr + (uint32_t)i + 1, ~0U);


        /* Add 9 for room for date and NUL terminator */
        if (i + 9 >= name_buf_alloc)
        {
            name_buf_alloc = 2*name_buf_alloc > 256 ? 2*name_buf_alloc : 256;
            name_buf = REALLOC(name_buf, char, name_buf_alloc);
            if (!name_buf)
                return NULL;
        }

        name_buf[i] = ch;

        if (ch == 0)
            break;

        if (ch < 32 || ch > 126)
        {
            name_buf[i] = 0;
            goto got_name;
        }
    }
    name_buf[i] = 0;

    ps = 1;
    i  = 0;
    for (s1 = s2 = name_buf; *s1; s1++)
        if (!isspace(*s1) || !ps)
        {
            *s2++ = *s1;
            ps = isspace(*s1);
            if (!ps)
                i = s2 - name_buf;
        }
    name_buf[i] = 0;

got_name:
    if (i == 0)
    {
        const size_t base_len = strlen(base_name);

        if (base_len + 9 >= name_buf_alloc)
        {
            name_buf_alloc =
                2*name_buf_alloc > base_len + 9u ? 2*name_buf_alloc 
                                                 : base_len + 9u;

            name_buf = REALLOC(name_buf, char, name_buf_alloc);
            if (!name_buf)
                return NULL;
        }

        strcpy(name_buf, base_name);
    }

    strip_bad_utf8(name_buf, name_buf);
    i = strlen(name_buf);

    if (year >= 1977 && year <= 2050)
        snprintf(name_buf + i, 8, " (%4d)", year);

    return name_buf;
}
#endif

/*
 * ============================================================================
 *  GRACEFUL_DEATH -- Die gracefully.
 * ============================================================================
 */
static void graceful_death(int x)
{
    if (intv.debugging && intv.debug.step_count)
    {
        fprintf(stderr, "Requesting debugger halt.\n");
        intv.debug.step_count = 0;
        return;
    } else if (intv.do_exit < 2)
    {
        if (intv.do_exit) fprintf(stderr, "\nOUCH!\n");
        fprintf(stderr,
                "\nRequesting exit:  Received signal %d.\n"
                "(You may need to press enter if you're at a prompt.)\n", x);
    } else
    {
        fprintf(stderr, "\nReceived 3 signals:  Aborting on signal %d.\n", x);
        exit(1);
    }
    intv.do_exit++;
}

/*
 * ============================================================================
 *  ELAPSED      -- Returns amount of time that's elapsed since the program
 *                  started, in CP1610 clock cycles (895kHz)
 * ============================================================================
 */
double elapsed(const bool restart)
{
    static double start;
    static int init = 0;
    double now;

    if (!init || restart)
    {
        start = get_time();
        init = 1;
    }

    now = get_time();

    return (now - start) * (intv.pal_mode ? 1000000. : 894886.25);
}

/*
 * ============================================================================
 *  DO_GUI_MODE  -- Implement the simple GUI mode remote controls on stdin.
 * ============================================================================
 */

static void do_gui_mode(void)
{
    char cmd;

    while (read(STDIN_FILENO, &cmd, 1) == 1)
    {
        switch (cmd)
        {
            case '\r' : case '\n' : goto na;        /* ignore CR, LF */
            case 'p'  : intv.do_pause = PAUSE_TOG;          break;
            case 'q'  : intv.do_exit  = 1;                  break;
            case 'r'  : intv.do_reset = 2;                  break;
            default   : putchar('!');  goto bad;
        }

        putchar('.');
bad:
        fflush(stdout);
na:     ;
    }
}


/*
 * ============================================================================
 *  In the beginning, there was a main....
 * ============================================================================
 */
extern int jlp_accel_on;
extern int lto_isa_enabled;
int jzintv_entry_point(int argc, char *argv[])
{
    /* jzIntvImGui: jzintv runs many times in the same process: reset the  */
    /* globals a previous game may have changed (2.3.2: crash launching a   */
    /* non JLP game after a JLP game).                                      */
    jlp_accel_on    = 0;
    lto_isa_enabled = 0;
    autosave_requested = 0;

    int iter = 0, arg;
    double cycles = 0, rate, irate, then, now, icyc;
    double disp_time = get_time(), reset_time = disp_time, curr_time = disp_time;
    double pause_until = disp_time;
    bool pause_key = false, was_paused = false;
    bool first = true;
    uint32_t s_cnt = 0;
    char title[128];

    /* -------------------------------------------------------------------- */
    /*  Sneak real quick and see if the user included -h, --help, -?, or    */
    /*  no flags whatsoever.  In those cases, print a message and leave.    */
    /* -------------------------------------------------------------------- */
    if (PLAT_MACOS != PLAT_MACOS_CLASSIC)
    {
        if (argc < 2)
        {
            license();
        }

        for (iter = 1; iter < argc; iter++)
        {
            if (!strcmp(argv[iter], "--help") ||
                !strcmp(argv[iter], "-h")     ||
                !strcmp(argv[iter], "-?"))
            {
                usage();
                return -10;     /* jzIntvImGui: usage() no more exits */
            }
        }
    }

    /* -------------------------------------------------------------------- */
    /*  Platform-specific initialization.                                   */
    /* -------------------------------------------------------------------- */
    if (plat_init())
    {
        fprintf(stderr, "Error initializing.\n");
        return -10;             /* jzIntvImGui: back to the GUI (was exit) */
    }

    /* -------------------------------------------------------------------- */
    /*  Temporary hack so ^C, kill work.                                    */
    /* -------------------------------------------------------------------- */
    signal( 2, graceful_death);
    signal(15, graceful_death);

    /* -------------------------------------------------------------------- */
    /*  Parse our arguments and go get an Intellivision!                    */
    /* -------------------------------------------------------------------- */
#if PLAT_MACOS == PLAT_MACOS_CLASSIC
    argc = ccommand( &argv );
#endif
#ifdef USE_AS_BACKEND
	optind=0;
#endif
reload:
    /* jzIntvImGui 3.0.4: no "PAUSED" kept from a game ended while paused:  */
    /* gfx_init draws a first frame inside cfg_init, before the main loop.  */
    gfx_osd_paused(false, NULL);
    jzintvimgui_turbo = 0;  /* 3.0.6: every game starts at its speed        */
    gfx_osd_turbo(false, NULL);
    /* jzIntvImGui: a configuration error goes back to the GUI (was exit). */
    /* 3.0.1: what is written on stderr meanwhile is also kept by the app,  */
    /* for its popup (the reason of the error; main.cpp).                   */
    jzintvimgui_stderr_capture(1);
    if (cfg_init(&intv, argc, argv) == -10)
    {
        jzintvimgui_stderr_capture(0);
        return -10;
    }
    jzintvimgui_stderr_capture(0);
    init_disp_width(0);
    jzp_flush();

    /* -------------------------------------------------------------------- */
    /*  On Windows, open \\.\UserPort\ if the program has requested         */
    /*  INTV2PC access.  This causes the UserPort driver to yield port      */
    /*  access, if UserPort is active.                                      */
    /* -------------------------------------------------------------------- */
    if (PLAT_WIN32 && (intv.i2pc0_port || intv.i2pc1_port))
    {
        FILE *UserPortFP;

        UserPortFP = fopen("\\\\.\\UserPort\\", "r");

        if (!UserPortFP)
        {
#if 0
            perror("fopen()");
            fprintf
            (
            stderr,
            "Warning: Unable to open \\\\.\\UserPort\\.\n"
            "         Under WinNT/2K/XP, jzIntv may be unable to use INTV2PC.\n"
            "         Win95/98/ME users can ignore this warning.\n"
            );
#endif
        }
    }

    /* -------------------------------------------------------------------- */
    /*  Set the window title.  If we recognize a standard Intellivision     */
    /*  ROM header at 0x5000, then also include the cartridge name.         */
    /* -------------------------------------------------------------------- */
    #if 1
    {
        const char *const r = release();
        const char *const n = cart_name();
        /*
        fprintf(stderr, "r = \'%s\', len = %d\n", r, (int)strlen(r));
        fprintf(stderr, "n = \'%s\', len = %d\n", n, (int)strlen(n));
        */
        /* jzIntvImGui: the title given by the app ("jzIntvImGui <v> - <game>"),   */
        /* if any; before, "jzintv <release> : <name in the ROM header>"       */
        if (jzintvimgui_window_title[0])
            snprintf(title, 128, "%s", jzintvimgui_window_title);
        else
            snprintf(title, 128, "jzintv %.32s : %.64s", r, n);
        title[127] = 0;
        /*
        fprintf(stderr, "t = \'%s\', len = %d\n", title, (int)strlen(title));
        */
        gfx_set_title(&intv.gfx,title);
    }
    #endif

    /* -------------------------------------------------------------------- */
    /*  Run the simulator.                                                  */
    /* -------------------------------------------------------------------- */
    jzp_printf("Starting jzIntv...\n");
    jzp_flush();

restart:

    now = elapsed(/* restart = */ true);
    while (now == elapsed(/* restart = */ false))    /* Burn some time. */
        ;

    icyc   = 0;
    s_cnt  = 0;
    cycles = 0;
    if (intv.rate_ctl > 0.0)
        speed_resync(&(intv.speed));

    if (!intv.debugging)
        intv.debug.step_count = -1;

    pause_key   = false;
    was_paused  = false;
    jzintvimgui_pause_changed(0);       /* jzIntvImGui                      */
    intv.do_onscreen = 0;               /* jzIntvImGui 3.0.3                */
    intv.do_turbo = 0;                  /* jzIntvImGui 3.0.6                */
    curr_time   = get_time();
    disp_time   = curr_time;
    pause_until = curr_time;

    if (first && intv.start_dly > 0)
        pause_until += intv.start_dly / 1000.;

    first = false;

    while (intv.do_exit == 0 && intv.do_reload == 0)
    {
        uint32_t max_step;
        uint32_t do_reset = intv.do_reset;

        if (intv.gui_mode)
            do_gui_mode();

        if (intv.do_dump)
        {
			jzp_printf("\nDump requested.\n");
            intv.do_dump = 0;
			save_state(0);
		}

        if (intv.do_load)
        {
			jzp_printf("\nLoad requested.\n");
            intv.do_load = 0;
			load_dump(0);
		}

        /* jzIntvImGui 3.0.3: ONSCREEN_* actions of the map (cfg/mapping.c) */
        /* for the on-screen controls of the app                            */
        if (intv.do_onscreen)
        {
            const uint32_t onscreen = intv.do_onscreen;
            intv.do_onscreen = 0;
            jzintvimgui_onscreen_action(onscreen);
        }

        /* jzIntvImGui 3.0.6: TURBO of the map (cfg/mapping.c)              */
        if (intv.do_turbo)
        {
            intv.do_turbo = 0;
            set_turbo(!jzintvimgui_turbo);
        }

        /* jzIntvImGui: the app goes in background / the game is resumed    */
        if (autosave_requested)
            autosave();

        if (jzintvimgui_resume_state &&
            intv.intv->periph.now >= RESUME_AFTER_CYCLES)
            resume_autosave();

        if (do_reset)
        {
            if (intv.do_reset == 2)
                intv.do_reset = 0;
            max_step = 1000; /* arbitrary */
            intv.gfx.scrshot |= GFX_RESET;
            gfx_vid_enable(&(intv.gfx), 0);
            if (s_cnt == 40)
                gfx_set_bord(&(intv.gfx), 0);
        } else
        {
            if (s_cnt > 140)
            {
                break;
            } else if (s_cnt)
            {
                s_cnt = 0;
                periph_reset(intv.intv);
            }
            /* This is incredibly hackish, and is an outgrowth of my
             * decoupled tick architecture.  */
            if (intv.cp1600.req_q.horizon > intv.cp1600.periph.now)
                max_step = 
                    (uint32_t)
                        (intv.cp1600.req_q.horizon - intv.cp1600.periph.now);
            else
                max_step = 5;
            if (max_step > 20000) max_step = 20000;
            if (max_step < 5) max_step = 5;
        }

#if 0
jzp_printf("cpu.now = %-8d  stic.now = %-8d diff = %-8d step = %-8d\n", (int)intv.cp1600.periph.now, (int)intv.stic.stic_cr.now, (int)intv.cp1600.periph.now-(int)intv.stic.stic_cr.now, (int)max_step);
#endif
        if (intv.gfx.req_pause && intv.do_pause == PAUSE_NOP)
        {
            intv.do_pause = PAUSE_2SEC;
            intv.gfx.req_pause = false;
        }

        if (intv.do_pause != PAUSE_NOP)
        {
            if (intv.do_pause == PAUSE_2SEC)
            {
                pause_until = curr_time + 2.0;
            } else
            {
                pause_key = intv.do_pause == PAUSE_TOG ? !pause_key
                          : intv.do_pause == PAUSE_OFF ? false : true;
                jzintvimgui_pause_changed(pause_key);   /* jzIntvImGui  */
            }

            intv.do_pause = PAUSE_NOP;
        }

        bool paused = pause_key || pause_until > curr_time;
        /* jzIntvImGui 3.0.1: "PAUSED" on the display while the game is     */
        /* paused (gfx.c; never in the screenshots). 3.0.3: only the pause  */
        /* asked for (pause_key), not the short waits of jzintv (the half   */
        /* second at the start in full screen, the 2 seconds after a change */
        /* of the window): "PAUSED" came for a moment at every start        */
        gfx_osd_paused(pause_key, intv.grom_img);

        if (was_paused && !paused)
            speed_resync(&(intv.speed));

        was_paused = paused;

        if (intv.do_evt_map_chgd)
        {
            pad_reset_inputs(&intv.pad0);
            pad_reset_inputs(&intv.pad1);
            intv.do_evt_map_chgd = 0;
        }

        if (paused || do_reset)
        {
            intv.gfx.dirty = 1;
            gfx_refresh(&intv.gfx);
            snd_play_silence(&(intv.snd));
            intv.event.periph.tick(AS_PERIPH(&intv.event), 0);
            /* jzIntvImGui 3.0.1: a screenshot asked while paused is      */
            /* written now (before, at the first frame after the pause,   */
            /* the only place of the request): the picture on display.    */
            if (paused && !do_reset && (intv.gfx.scrshot & GFX_SHOT))
            {
                gfx_scrshot(&intv.gfx);
                intv.gfx.scrshot &= ~GFX_SHOT;
            }
            plat_delay(1000/240);
        } else
        {
            intv.gfx.scrshot &= ~GFX_RESET;
            cycles += periph_tick(AS_PERIPH(intv.intv), max_step);
        }

        if (!intv.debugging && intv.debug.step_count == 0)
            intv.debug.step_count = -1;

        curr_time = get_time();

        if (!intv.debugging && !do_reset && (curr_time > disp_time + 1.0))
        {
            disp_time = curr_time;
            then  = now;
            now   = elapsed(0);
            rate  = (cycles / now);
            if (now - then > 0.01)
            {
                irate = (cycles - icyc) / (now - then);
                icyc  = cycles;

                jzp_printf("Rate: [%6.2f%% %6.2f%%]  Drop Gfx:[%6.2f%% %6d] "
                       "Snd:[%6.2f%% %2d %6.3f]\r",
                        rate * 100., irate * 100.,
                        100. * intv.gfx.tot_dropped_frames / intv.gfx.tot_frames,
                        (int)intv.gfx.tot_dropped_frames,
                        100. * intv.snd.mixbuf.tot_drop / intv.snd.tot_frame,
                        (int)intv.snd.mixbuf.tot_drop,
                        (double)intv.snd.tot_dirty / intv.snd.tot_frame);

#if 0
                jzp_printf("speed: min=%-8d max=%-8d thresh=%-8.1f frame=%-8d\n",
                        intv.speed.periph.min_tick,
                        intv.speed.periph.max_tick,
                        intv.speed.threshold * 1e6,
                        intv.gfx.tot_frames);
#endif
                jzp_flush();
            }

            if (curr_time > (reset_time + 60.0))
            {
                reset_time = curr_time;
                then = elapsed(1);
                cycles = icyc = 0;
            }
        }

        if (do_reset)
        {
            intv.cp1600.r[7] = 0x1000;
            gfx_vid_enable(&(intv.gfx), 0);
            s_cnt++;
            debug_fault_detected = DEBUG_NO_FAULT;
        }

        if (debug_fault_detected && !intv.debugging && plat_is_batch_mode())
            intv.do_exit = -1;
    }

    uint64_t seed = 0x2A3A4A5A;

    arg = 0;
    gfx_set_bord  (&(intv.gfx), 0);
    gfx_vid_enable(&(intv.gfx), 1);
    intv.gfx.scrshot |= GFX_RESET;
    iter = 0;

    while (intv.do_exit == 0 && intv.do_reload == 0)
    {
        int i, j;
        uint8_t p;

        if (intv.gui_mode)
            do_gui_mode();

        /* jzIntvImGui: the machine is off here, nothing to save; without    */
        /* this, event_sdl.c would never read the events again               */
        autosave_requested = 0;

        if (intv.do_reset) arg = 1;
        if ((intv.do_reset == 0 && arg) || intv.do_reset == 2)
        {
            intv.do_reset = 0;

            p = intv.stic.raw[0x2C] & 15;
            for (i = 0; i < 160 * 200; i++)
                intv.stic.disp[i] = p;

            gfx_set_bord(&(intv.gfx), p);
            intv.gfx.scrshot &= ~GFX_RESET;
            periph_reset(intv.intv);
            goto restart;
        }

        int fade = iter < 60 ? (60 - iter) / 4 : 0;
        for (i = 0; i < 160 * 200; i++)
        {
            for (j = 0; j < 4; j++)
                seed = (seed >> 1) ^ (seed & 1 ? 0xD800000000000000u : 0);

            p = (seed & 0xF) + 17 + fade;
            if (p > 31) p = 31;

            intv.stic.disp[i] = p;
        }
        if (iter < 100)
        {
            snd_play_static(&intv.snd);
            iter++;
        } else
        {
            snd_play_silence(&(intv.snd));
            fake_osd(intv.stic.disp, (uint32_t)seed);
        }

        intv.gfx.dirty = 1;
        gfx_refresh(&intv.gfx);
        intv.event.periph.tick(AS_PERIPH(&intv.event), 0);
        plat_delay(1000/60);
    }

    /* Record the do_exit state, as cfg_dtor wipes it. */
    int exit_flag = intv.do_exit;

    if (exit_flag)
        jzp_printf(
            exit_flag > 0 ? "\nExited on user request.\n"
                          : "\nExited because game crashed.\n");
    cfg_dtor(&intv);

    if (intv.do_reload)
    {
        intv.do_reload = 0;
        jzp_printf("\nAttempting reload.\n");
        goto reload;
    }

    return exit_flag < 0 ? -exit_flag : 0;
}


#include "cp1600/op_decode.h"
#include "cp1600/op_exec.h"

/*
 * ============================================================================
 *  DUMP_STATE   -- Called by op_exec:fn_HLT.  Dumps state of universe.
 * ============================================================================
 */

void dump_state(void)
{
    FILE *f;
    uint32_t i, j, addr, data;

    f = fopen("dump.mem","wb");
    if (!f)
    {
        perror("fopen(\"dump.mem\", \"w\")");
        jzp_printf("couldn't open dump.mem, not dumping memory.\n");
    }
    else
    {
        intv.debug.show_rd = 0;
        intv.debug.show_wr = 0;
        for (addr = 0; addr <= 0xFFFF; addr++)
        {
            data = periph_peek(AS_PERIPH(intv.intv), AS_PERIPH(intv.intv),
                               addr, 0);
            fputc((data >> 8) & 0xFF, f);
            fputc((data     ) & 0xFF, f);
        }

        fclose(f);
    }

    f = fopen("dump.cpu", "wb");
    if (!f)
    {
        perror("fopen(\"dump.cpu\", \"w\")");
        jzp_printf("couldn't open dump.cpu, not dumping cpu info.\n"); return;
    }

    fprintf(f, "CP-1600 State Dump\n");
    fprintf(f, "Tot Cycles:   %" U64_FMT "\n", intv.cp1600.tot_cycle);
    fprintf(f, "Tot Instrs:   %" U64_FMT "\n", intv.cp1600.tot_instr);
    fprintf(f, "Tot Cache:    %" U64_FMT "\n", intv.cp1600.tot_cache);
    fprintf(f, "Tot NonCache: %" U64_FMT "\n", intv.cp1600.tot_noncache);
    fprintf(f, "Registers:    %.4x %.4x %.4x %.4x %.4x %.4x %.4x %.4x\n",
            intv.cp1600.r[0], intv.cp1600.r[1],
            intv.cp1600.r[2], intv.cp1600.r[3],
            intv.cp1600.r[4], intv.cp1600.r[5],
            intv.cp1600.r[6], intv.cp1600.r[7]);
    fprintf(f, "Flags:        S:%d C:%d O:%d Z:%d I:%d D:%d intr:%d irq:%d\n",
            intv.cp1600.S, intv.cp1600.C, intv.cp1600.O, intv.cp1600.Z,
            intv.cp1600.I, intv.cp1600.D,
            intv.cp1600.intr, intv.cp1600.req_ack_state);

    fprintf(f, "Cacheability Map:\n");

    for (i = 0; i < 1 << (CP1600_MEMSIZE-CP1600_DECODE_PAGE - 5); i++)
    {
        addr = (i << (CP1600_DECODE_PAGE + 5));

        fprintf(f, "   %.4x-%.4x:", addr, addr+(32<<CP1600_DECODE_PAGE)-1);
        for (j = 0; j < 32; j++)
        {
            fprintf(f, " %d", 1 & (intv.cp1600.cacheable[i] >> j));
        }
        fprintf(f, "\n");
    }


    fprintf(f,"Decoded Instruction Map:\n");

    for (i = 0; i < 1 << (CP1600_MEMSIZE - 6); i++)
    {
        addr = i << 6;

        fprintf(f, "   %.4x-%.4x:", addr, addr + 63);
        for (j = 0; j < 64; j++)
        {
            fprintf(f, "%c",
                    intv.cp1600.execute[addr + j] == fn_decode_1st ? '-' :
                    intv.cp1600.execute[addr + j] == fn_decode     ? 'N' :
                    intv.cp1600.execute[addr + j] == fn_invalid    ? '!' :
                                                                     'C');
        }
        fprintf(f, "\n");
    }

    fclose(f);
}

/*
 * ============================================================================
 *  SAVE_STATE
 * ============================================================================
 */

/* ------------------------------------------------------------------------ */
/*  Save-state file format.  The file starts with a header that load_dump() */
/*  checks BEFORE touching the machine: a file of another format (also the  */
/*  files without header written before 2026-11-11, "format 1"), of another */
/*  game or cut short is refused, and the running game goes on untouched.   */
/*  Change SAVESTATE_VERSION whenever the data written below changes.       */
/* ------------------------------------------------------------------------ */
#define SAVESTATE_MAGIC   "JZINTVSS"
#define SAVESTATE_VERSION (2u)

typedef struct savestate_hdr
{
    char        magic[8];   /* SAVESTATE_MAGIC, no terminator               */
    uint32_t    version;    /* SAVESTATE_VERSION                            */
    uint32_t    rom_crc;    /* CRC-32 of the game file                      */
    uint32_t    size;       /* Size of the whole file, header included      */
} savestate_hdr_t;

/* CRC-32 of the running game's file, computed again when the game changes  */
/* (the same process may run many games, e.g. inside a frontend).            */
static uint32_t savestate_rom_crc(void)
{
    static uint32_t crc = 0;
    static char crc_fn[1024] = "";
    const char *const fn = intv.fn_game ? intv.fn_game : "";

    if (strcmp(crc_fn, fn))
    {
        crc = *fn ? file_crc32(fn) : 0;
        snprintf(crc_fn, sizeof(crc_fn), "%s", fn);
    }
    return crc;
}

/* Path for the save-state file: $JZINTV_SAVESTATE if set, else "dump.sav".
 * altname==1 selects a ".chk" companion file (debug verification only),
 * altname==SAVESTATE_AUTO the automatic save of jzIntvImGui (<crc>.auto.sav). */
static const char *savestate_path(int altname)
{
    static char buf[1200], def[1200];
    /* Priority: 1) $JZINTV_SAVESTATE = explicit full path override.            */
    const char *base = getenv("JZINTV_SAVESTATE");
    if (!base || !*base)
    {
        const char *fn = intv.fn_game;
        if (fn && *fn)
        {
            /* Name the save by the ROM's CRC32 (its CONTENT, not its filename), */
            /* so a renamed ROM still finds its save and different games in one   */
            /* folder never collide.  Formatted as 8 hex digits [0-9a-f] -> a    */
            /* filename valid on every filesystem.                              */
            /*   2) $JZINTV_SAVEDIR/<crc>.sav  (set by a frontend)              */
            /*   3) <ROM's directory>/<crc>.sav  (desktop default)              */
            const char *dir = getenv("JZINTV_SAVEDIR");
            char dbuf[1024];
            const uint32_t crc = savestate_rom_crc();
            if (dir && *dir)
                snprintf(dbuf, sizeof(dbuf), "%s", dir);
            else
            {
                char *bn, *bs;                     /* keep just the ROM's dir   */
                snprintf(dbuf, sizeof(dbuf), "%s", fn);
                bn = strrchr(dbuf, '/');
                bs = strrchr(dbuf, '\\');
                if (bs > bn) bn = bs;
                if (bn) *bn = '\0'; else dbuf[0] = '\0';
            }
            if (dbuf[0])
                snprintf(def, sizeof(def), "%s/%08x.sav", dbuf, (unsigned)crc);
            else
                snprintf(def, sizeof(def), "%08x.sav", (unsigned)crc);
            base = def;
        }
        else base = "dump.sav";                    /* no game loaded: fallback  */
    }
    if (altname == SAVESTATE_AUTO)
    {
        const size_t len = strlen(base);           /* <crc>.sav -> <crc>.auto.sav */
        if (len > 4 && !strcmp(base + len - 4, ".sav"))
            snprintf(buf, sizeof(buf), "%.*s.auto.sav", (int)(len - 4), base);
        else
            snprintf(buf, sizeof(buf), "%s.auto.sav", base);
        return buf;
    }
    if (altname) { snprintf(buf, sizeof(buf), "%s.chk", base); return buf; }
    return base;
}

/* Returns 0 if the whole file was written, -1 otherwise. */
int save_state(int altname)
{
#if 0
    UNUSED(altname);
    jzp_printf("Loading and saving dumps currently disabled.\n");
    return -1;
#else
    FILE *f;
    int addr, i, k;
	unsigned short data;

	f = fopen(savestate_path(altname), "wb");
    if (!f)
    {
        perror("fopen(\"dump.sav\", \"w\")");
        jzp_printf("couldn't open dump.sav.\n");
        if (!altname) gfx_osd_message("SAVE FAILED", intv.grom_img);

		return -1;
    }

    /* Header: its size field is written again once the file is complete.  */
    savestate_hdr_t hdr;
    memset(&hdr, 0, sizeof(hdr));
    memcpy(hdr.magic, SAVESTATE_MAGIC, sizeof(hdr.magic));
    hdr.version = SAVESTATE_VERSION;
    hdr.rom_crc = savestate_rom_crc();
    fwrite(&hdr, sizeof(hdr), 1, f);

    char phase[7];
    memcpy(phase, "phase_1", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    fwrite(&intv.cp1600.periph.addr_base, sizeof(intv.cp1600.periph.addr_base), 1, f);
    fwrite(&intv.cp1600.periph.addr_mask, sizeof(intv.cp1600.periph.addr_mask), 1, f);
    fwrite(&intv.cp1600.periph.now, sizeof(intv.cp1600.periph.now), 1, f);
    fwrite(&intv.cp1600.periph.min_tick, sizeof(intv.cp1600.periph.min_tick), 1, f);
    fwrite(&intv.cp1600.periph.max_tick, sizeof(intv.cp1600.periph.max_tick), 1, f);
    fwrite(&intv.cp1600.periph.next_tick, sizeof(intv.cp1600.periph.next_tick), 1, f);

    fwrite(&intv.cp1600.snoop.addr_base, sizeof(intv.cp1600.snoop.addr_base), 1, f);
    fwrite(&intv.cp1600.snoop.addr_mask, sizeof(intv.cp1600.snoop.addr_mask), 1, f);
    fwrite(&intv.cp1600.snoop.now, sizeof(intv.cp1600.snoop.now), 1, f);
    fwrite(&intv.cp1600.snoop.min_tick, sizeof(intv.cp1600.snoop.min_tick), 1, f);
    fwrite(&intv.cp1600.snoop.max_tick, sizeof(intv.cp1600.snoop.max_tick), 1, f);
    fwrite(&intv.cp1600.snoop.next_tick, sizeof(intv.cp1600.snoop.next_tick), 1, f);

    fwrite(&intv.cp1600.tot_cycle, sizeof(intv.cp1600.tot_cycle), 1, f);
    fwrite(&intv.cp1600.tot_instr, sizeof(intv.cp1600.tot_instr), 1, f);
    fwrite(&intv.cp1600.tot_cache, sizeof(intv.cp1600.tot_cache), 1, f);
    fwrite(&intv.cp1600.tot_noncache, sizeof(intv.cp1600.tot_noncache), 1, f);

    for (i = 0; i <= 7; i++)
    {
        fwrite(&intv.cp1600.r[i], sizeof(intv.cp1600.r[i]), 1, f);
    }

    fwrite(&intv.cp1600.S, sizeof(intv.cp1600.S), 1, f);
    fwrite(&intv.cp1600.C, sizeof(intv.cp1600.C), 1, f);
    fwrite(&intv.cp1600.O, sizeof(intv.cp1600.O), 1, f);
    fwrite(&intv.cp1600.Z, sizeof(intv.cp1600.Z), 1, f);
    fwrite(&intv.cp1600.I, sizeof(intv.cp1600.I), 1, f);
    fwrite(&intv.cp1600.D, sizeof(intv.cp1600.D), 1, f);

    fwrite(&intv.cp1600.intr, sizeof(intv.cp1600.intr), 1, f);

    /* Interrupt/bus request queue - POD part only (skip fn pointers).       */
    /* WAS MISSING -> stale horizon caused Rate blow-up + frozen input.      */
    fwrite(&intv.cp1600.req_q.horizon, sizeof(intv.cp1600.req_q.horizon), 1, f);
    fwrite(intv.cp1600.req_q.req,      sizeof(intv.cp1600.req_q.req),      1, f);
    fwrite(&intv.cp1600.req_q.wr,      sizeof(intv.cp1600.req_q.wr),       1, f);
    fwrite(&intv.cp1600.req_q.rd,      sizeof(intv.cp1600.req_q.rd),       1, f);

//  fwrite(&intv.cp1600.req_bus.intrq, sizeof(intv.cp1600.req_bus.intrq), 1, f);

    memcpy(phase, "phase_2", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

//  fwrite(&intv.cp1600.req_bus.intrq_until, sizeof(intv.cp1600.req_bus.intrq_until), 1, f);
//  fwrite(&intv.cp1600.req_bus.busrq_until, sizeof(intv.cp1600.req_bus.busrq_until), 1, f);
//  fwrite(&intv.cp1600.req_bus.next_intrq, sizeof(intv.cp1600.req_bus.next_intrq), 1, f);
//  fwrite(&intv.cp1600.req_bus.next_busrq, sizeof(intv.cp1600.req_bus.next_busrq), 1, f);
//  fwrite(&intv.cp1600.req_bus.intak, sizeof(intv.cp1600.req_bus.intak), 1, f);
//  fwrite(&intv.cp1600.req_bus.busak, sizeof(intv.cp1600.req_bus.busak), 1, f);

    memcpy(phase, "phase_3", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    fwrite(&intv.cp1600.oldpc, sizeof(intv.cp1600.oldpc), 1, f);
    fwrite(&intv.cp1600.ext, sizeof(intv.cp1600.ext), 1, f);
    fwrite(&intv.cp1600.int_vec, sizeof(intv.cp1600.int_vec), 1, f);

    memcpy(phase, "phase_4", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    for (i = 0; i < 1 << (CP1600_MEMSIZE-CP1600_DECODE_PAGE - 5); i++)
    {
        fwrite(&intv.cp1600.cacheable[i], sizeof(intv.cp1600.cacheable[i]), 1, f);
    }

    memcpy(phase, "phase_5", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

//  fwrite(&intv.cp1600.instr_tick_per, sizeof(intv.cp1600.instr_tick_per), 1, f);

	for (addr = 0; addr <= 0xFFFF; addr++)
	{
		data = periph_peek(AS_PERIPH(intv.intv), AS_PERIPH(intv.intv),
						   addr, 0);
        fwrite(&data, sizeof(data), 1, f);
	}

    memcpy(phase, "phase_6", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    fwrite(&intv.stic.stic_cr.addr_base, sizeof(intv.stic.stic_cr.addr_base), 1, f);
    fwrite(&intv.stic.stic_cr.addr_mask, sizeof(intv.stic.stic_cr.addr_mask), 1, f);
    fwrite(&intv.stic.stic_cr.now, sizeof(intv.stic.stic_cr.now), 1, f);
    fwrite(&intv.stic.stic_cr.min_tick, sizeof(intv.stic.stic_cr.min_tick), 1, f);
    fwrite(&intv.stic.stic_cr.max_tick, sizeof(intv.stic.stic_cr.max_tick), 1, f);
    fwrite(&intv.stic.stic_cr.next_tick, sizeof(intv.stic.stic_cr.next_tick), 1, f);

    fwrite(&intv.stic.snoop_btab.addr_base, sizeof(intv.stic.snoop_btab.addr_base), 1, f);
    fwrite(&intv.stic.snoop_btab.addr_mask, sizeof(intv.stic.snoop_btab.addr_mask), 1, f);
    fwrite(&intv.stic.snoop_btab.now, sizeof(intv.stic.snoop_btab.now), 1, f);
    fwrite(&intv.stic.snoop_btab.min_tick, sizeof(intv.stic.snoop_btab.min_tick), 1, f);
    fwrite(&intv.stic.snoop_btab.max_tick, sizeof(intv.stic.snoop_btab.max_tick), 1, f);
    fwrite(&intv.stic.snoop_btab.next_tick, sizeof(intv.stic.snoop_btab.next_tick), 1, f);

    fwrite(&intv.stic.snoop_gram.addr_base, sizeof(intv.stic.snoop_gram.addr_base), 1, f);
    fwrite(&intv.stic.snoop_gram.addr_mask, sizeof(intv.stic.snoop_gram.addr_mask), 1, f);
    fwrite(&intv.stic.snoop_gram.now, sizeof(intv.stic.snoop_gram.now), 1, f);
    fwrite(&intv.stic.snoop_gram.min_tick, sizeof(intv.stic.snoop_gram.min_tick), 1, f);
    fwrite(&intv.stic.snoop_gram.max_tick, sizeof(intv.stic.snoop_gram.max_tick), 1, f);
    fwrite(&intv.stic.snoop_gram.next_tick, sizeof(intv.stic.snoop_gram.next_tick), 1, f);

//  fwrite(&intv.stic.req_bus->intrq, sizeof(intv.stic.req_bus->intrq), 1, f);
//  fwrite(&intv.stic.req_bus->intrq_until, sizeof(intv.stic.req_bus->intrq_until), 1, f);
//  fwrite(&intv.stic.req_bus->busrq_until, sizeof(intv.stic.req_bus->busrq_until), 1, f);
//  fwrite(&intv.stic.req_bus->next_intrq, sizeof(intv.stic.req_bus->next_intrq), 1, f);
//  fwrite(&intv.stic.req_bus->next_busrq, sizeof(intv.stic.req_bus->next_busrq), 1, f);
//  fwrite(&intv.stic.req_bus->intak, sizeof(intv.stic.req_bus->intak), 1, f);
//  fwrite(&intv.stic.req_bus->busak, sizeof(intv.stic.req_bus->busak), 1, f);

//  fwrite(&intv.stic.cp_row, sizeof(intv.stic.cp_row), 1, f);
    fwrite(&intv.stic.prev_vid_enable, sizeof(intv.stic.prev_vid_enable), 1, f);
    fwrite(&intv.stic.vid_enable, sizeof(intv.stic.vid_enable), 1, f);
    fwrite(&intv.stic.mode, sizeof(intv.stic.mode), 1, f);
    fwrite(&intv.stic.p_mode, sizeof(intv.stic.p_mode), 1, f);
    fwrite(&intv.stic.bt_dirty, sizeof(intv.stic.bt_dirty), 1, f);
    fwrite(&intv.stic.gr_dirty, sizeof(intv.stic.gr_dirty), 1, f);
    fwrite(&intv.stic.ob_dirty, sizeof(intv.stic.ob_dirty), 1, f);

    fwrite(&intv.stic.rand_mem, sizeof(intv.stic.rand_mem), 1, f);
    fwrite(&intv.stic.pal, sizeof(intv.stic.pal), 1, f);
    fwrite(&intv.stic.drop_frame, sizeof(intv.stic.drop_frame), 1, f);
    fwrite(&intv.stic.gmem_accessible, sizeof(intv.stic.gmem_accessible), 1, f);
    fwrite(&intv.stic.stic_accessible, sizeof(intv.stic.stic_accessible), 1, f);
    /* frame-timing anchors: WERE MISSING -> caused stic_generate_reqs assert */
    fwrite(&intv.stic.eff_cycle,         sizeof(intv.stic.eff_cycle),         1, f);
    fwrite(&intv.stic.vid_enable_cutoff, sizeof(intv.stic.vid_enable_cutoff), 1, f);
    fwrite(&intv.stic.next_frame_render, sizeof(intv.stic.next_frame_render), 1, f);
    fwrite(&intv.stic.last_frame_intrq,  sizeof(intv.stic.last_frame_intrq),  1, f);
    fwrite(&intv.stic.next_frame_intrq,  sizeof(intv.stic.next_frame_intrq),  1, f);
//  fwrite(&intv.stic.next_irq, sizeof(intv.stic.next_irq), 1, f);

    memcpy(phase, "phase_7", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

//  fwrite(&intv.stic.phase, sizeof(intv.stic.phase), 1, f);
//  fwrite(&intv.stic.next_phase, sizeof(intv.stic.next_phase), 1, f);

    memcpy(phase, "phase_8", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    for (i=0; i<0x40; i++) {
        fwrite(&intv.stic.raw[i], sizeof(intv.stic.raw[i]), 1, f);
    }

    for (i=0; i<0x140 * 8; i++) {
        fwrite(&intv.stic.gmem[i], sizeof(intv.stic.gmem[i]), 1, f);
    }

//  fwrite(&intv.stic.fifo_ptr, sizeof(intv.stic.fifo_ptr), 1, f);

    memcpy(phase, "phase8a", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    for (i=0; i<240; i++) {
        fwrite(&intv.stic.btab_sr[i], sizeof(intv.stic.btab_sr[i]), 1, f);
    }
    for (i=0; i<240; i++) {
        fwrite(&intv.stic.btab[i], sizeof(intv.stic.btab[i]), 1, f);
    }
    for (i=0; i<12; i++) {
        fwrite(&intv.stic.last_bg[i], sizeof(intv.stic.last_bg[i]), 1, f);
    }
    memcpy(phase, "phase8b", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    fwrite(&intv.stic.time, sizeof(intv.stic.time), 1, f);

    memcpy(phase, "phase8c", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    for (i=0; i<240*8; i++) {
        fwrite(&intv.stic.bt_bmp[i], sizeof(intv.stic.bt_bmp[i]), 1, f);
    }
    for (i=0; i<16*16  / 8; i++) {
        fwrite(&intv.stic.mob_img[i], sizeof(intv.stic.mob_img[i]), 1, f);
    }
    for (i=0; i<8; i++) {
        for (k=0; k<16; k++) {
            fwrite(&intv.stic.mob_bmp[i][k], sizeof(intv.stic.mob_bmp[i][k]), 1, f);
        }
    }
    for (i=0; i<192*224 / 8; i++) {
        fwrite(&intv.stic.mpl_img[i], sizeof(intv.stic.mpl_img[i]), 1, f);
    }
    for (i=0; i<192*224 /32; i++) {
        fwrite(&intv.stic.mpl_vsb[i], sizeof(intv.stic.mpl_vsb[i]), 1, f);
    }
    for (i=0; i<192*224 /32; i++) {
        fwrite(&intv.stic.mpl_pri[i], sizeof(intv.stic.mpl_pri[i]), 1, f);
    }
    /* xbt_img/xbt_bmp are 192x112 (format 1 wrote them as 192x224, past   */
    /* the end of the arrays).                                              */
    for (i=0; i<192*112 / 8; i++) {
        fwrite(&intv.stic.xbt_img[i], sizeof(intv.stic.xbt_img[i]), 1, f);
    }
    for (i=0; i<192*112 /32; i++) {
        fwrite(&intv.stic.xbt_bmp[i], sizeof(intv.stic.xbt_bmp[i]), 1, f);
    }
    for (i=0; i<192*224 / 8; i++) {
        fwrite(&intv.stic.image[i], sizeof(intv.stic.image[i]), 1, f);
    }

    memcpy(phase, "phase8d", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    for (i=0; i<8; i++) {
        for (k=0; k<4; k++) {
            fwrite(&intv.stic.gfx->bbox[i][k], sizeof(intv.stic.gfx->bbox[i][k]), 1, f);
        }
    }

    fwrite(&intv.stic.gfx->dirty, sizeof(intv.stic.gfx->dirty), 1, f);
    fwrite(&intv.stic.gfx->drop_frame, sizeof(intv.stic.gfx->drop_frame), 1, f);
    fwrite(&intv.stic.gfx->dropped_frames, sizeof(intv.stic.gfx->dropped_frames), 1, f);
    fwrite(&intv.stic.gfx->tot_frames, sizeof(intv.stic.gfx->tot_frames), 1, f);
    fwrite(&intv.stic.gfx->tot_dropped_frames, sizeof(intv.stic.gfx->tot_dropped_frames), 1, f);

    fwrite(&intv.stic.gfx->b_color, sizeof(intv.stic.gfx->b_color), 1, f);
    fwrite(&intv.stic.gfx->b_dirty, sizeof(intv.stic.gfx->b_dirty), 1, f);
    fwrite(&intv.stic.gfx->x_blank, sizeof(intv.stic.gfx->x_blank), 1, f);
    fwrite(&intv.stic.gfx->y_blank, sizeof(intv.stic.gfx->y_blank), 1, f);
    fwrite(&intv.stic.gfx->x_delay, sizeof(intv.stic.gfx->x_delay), 1, f);
    fwrite(&intv.stic.gfx->y_delay, sizeof(intv.stic.gfx->y_delay), 1, f);
    fwrite(&intv.stic.gfx->debug_blank, sizeof(intv.stic.gfx->debug_blank), 1, f);

    memcpy(phase, "phase8e", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    fwrite(&intv.stic.gfx->periph.addr_base, sizeof(intv.stic.gfx->periph.addr_base), 1, f);
    fwrite(&intv.stic.gfx->periph.addr_mask, sizeof(intv.stic.gfx->periph.addr_mask), 1, f);
    fwrite(&intv.stic.gfx->periph.now, sizeof(intv.stic.gfx->periph.now), 1, f);
    fwrite(&intv.stic.gfx->periph.min_tick, sizeof(intv.stic.gfx->periph.min_tick), 1, f);
    fwrite(&intv.stic.gfx->periph.max_tick, sizeof(intv.stic.gfx->periph.max_tick), 1, f);
    fwrite(&intv.stic.gfx->periph.next_tick, sizeof(intv.stic.gfx->periph.next_tick), 1, f);

    fwrite(&intv.stic.gfx->periph.next_tick, sizeof(intv.stic.gfx->periph.next_tick), 1, f);

    memcpy(phase, "phase_9", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

#if 0
	for (k=0; k<32; k++) {
        fwrite(&intv.exec.banksw[k], sizeof(intv.exec.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.exec2.banksw[k], sizeof(intv.exec2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.sys_ram.banksw[k], sizeof(intv.sys_ram.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.sys_ram2.banksw[k], sizeof(intv.sys_ram2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.scr_ram.banksw[k], sizeof(intv.scr_ram.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.glt_ram.banksw[k], sizeof(intv.glt_ram.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.game0.banksw[k], sizeof(intv.game0.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.game1.banksw[k], sizeof(intv.game1.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.game2.banksw[k], sizeof(intv.game2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.ecs0.banksw[k], sizeof(intv.ecs0.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.ecs1.banksw[k], sizeof(intv.ecs1.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.ecs2.banksw[k], sizeof(intv.ecs2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fwrite(&intv.ecs_ram.banksw[k], sizeof(intv.ecs_ram.banksw[k]), 1, f);
	}
#endif

    memcpy(phase, "phase10", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

	for (k=0; k<4096 + 256; k++) {
        fwrite(&intv.exec_img[k], sizeof(intv.exec_img[k]), 1, f);
	}
	for (k=0; k<2048; k++) {
        fwrite(&intv.grom_img[k], sizeof(intv.grom_img[k]), 1, f);
	}
	for (k=0; k<4096 * 3; k++) {
        fwrite(&intv.ecs_img[k], sizeof(intv.ecs_img[k]), 1, f);
	}

    /* ECS ROM paging (bank-switch) state - dynamic, NOT captured by the 64K   */
    /* poke.  ECS RAM ($4000) and ECS-PSG regs ($00F0) already are.  Harmless   */
    /* for non-ECS games (fields exist, stay 0).                               */
    fwrite(&intv.ecs.rom[0].page_sel, sizeof(intv.ecs.rom[0].page_sel), 1, f);
    fwrite(&intv.ecs.rom[1].page_sel, sizeof(intv.ecs.rom[1].page_sel), 1, f);
    fwrite(&intv.ecs.rom[2].page_sel, sizeof(intv.ecs.rom[2].page_sel), 1, f);

    memcpy(phase, "phase1v", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    /* Intellivoice (SP0256) speech-chip state - POD only.  Skips periph (audio */
    /* timeline: handled like snd/psg, never saved nor time-shifted), the audio */
    /* buffers/windowing, and every pointer (rom pages, scratch, sample files). */
    /* What remains is the microsequencer + FIFO + 12-pole LPC filter, i.e.     */
    /* "what it is currently saying".  Harmless for non-Intellivoice games      */
    /* (the struct exists, stays zero).  Counters here are relative, not        */
    /* absolute cycle stamps, so they are NOT time-shifted on load.             */
    fwrite(&intv.ivoice.filt,      sizeof(intv.ivoice.filt),      1, f);
    fwrite(&intv.ivoice.silent,    sizeof(intv.ivoice.silent),    1, f);
    fwrite(&intv.ivoice.lrq,       sizeof(intv.ivoice.lrq),       1, f);
    fwrite(&intv.ivoice.ald,       sizeof(intv.ivoice.ald),       1, f);
    fwrite(&intv.ivoice.pc,        sizeof(intv.ivoice.pc),        1, f);
    fwrite(&intv.ivoice.stack,     sizeof(intv.ivoice.stack),     1, f);
    fwrite(&intv.ivoice.fifo_sel,  sizeof(intv.ivoice.fifo_sel),  1, f);
    fwrite(&intv.ivoice.halted,    sizeof(intv.ivoice.halted),    1, f);
    fwrite(&intv.ivoice.mode,      sizeof(intv.ivoice.mode),      1, f);
    fwrite(&intv.ivoice.page,      sizeof(intv.ivoice.page),      1, f);
    fwrite(&intv.ivoice.fifo_head, sizeof(intv.ivoice.fifo_head), 1, f);
    fwrite(&intv.ivoice.fifo_tail, sizeof(intv.ivoice.fifo_tail), 1, f);
    fwrite(&intv.ivoice.fifo_bitp, sizeof(intv.ivoice.fifo_bitp), 1, f);
    fwrite(intv.ivoice.fifo,       sizeof(intv.ivoice.fifo),      1, f);

    memcpy(phase, "phase11", sizeof(phase));
	fwrite(phase, sizeof(phase), 1, f);

    // Write periph's notion of 'now'
    fwrite(&intv.intv->periph.now, sizeof(intv.intv->periph.now), 1, f);

    /* Complete the header with the size of the file. */
    hdr.size = (uint32_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    fwrite(&hdr, sizeof(hdr), 1, f);

    const int write_err = ferror(f);
    if (fclose(f) || write_err)
    {
        jzp_printf("ERROR:  could not write the save state '%s'.\n",
                   savestate_path(altname));
        if (!altname) gfx_osd_message("SAVE FAILED", intv.grom_img);
        return -1;
    }
    if (!altname)
        gfx_osd_message("STATE SAVED", intv.grom_img);
    return 0;
#endif
}


/* ======================================================================== */
/*  JZINTV_TIME_SHIFT                                                        */
/*  Add a signed delta to EVERY absolute cycle-timestamp in the machine.    */
/*  Used by load_dump() to rebase a saved state onto the current timeline    */
/*  (uint64 modular arithmetic makes the shift exact even on wrap).         */
/*  NOTE: only .now (uint64 absolute) and the STIC/req_q absolute times are  */
/*  shifted -- min_tick/max_tick/next_tick are uint32 *durations* (relative) */
/*  and audio (snd/psg/ivoice) is NOT touched: it was never saved and is     */
/*  already on the current timeline.                                        */
/* ======================================================================== */
static void jzintv_time_shift(int64_t d)
{
    int i;
    intv.cp1600.periph.now    += d;
    intv.cp1600.snoop.now     += d;
    intv.cp1600.req_q.horizon += d;
    for (i = 0; i < REQ_Q_DEPTH; i++)
    {
        intv.cp1600.req_q.req[i].start     += d;
        intv.cp1600.req_q.req[i].end       += d;
        intv.cp1600.req_q.req[i].ack_cycle += d;
    }
    intv.stic.stic_cr.now       += d;
    intv.stic.snoop_btab.now    += d;
    intv.stic.snoop_gram.now    += d;
    intv.stic.gmem_accessible   += d;
    intv.stic.stic_accessible   += d;
    intv.stic.eff_cycle         += d;
    intv.stic.vid_enable_cutoff += d;
    intv.stic.next_frame_render += d;
    intv.stic.last_frame_intrq  += d;
    intv.stic.next_frame_intrq  += d;
    intv.stic.gfx->periph.now   += d;
    intv.intv->periph.now       += d;
}

/*
 * ============================================================================
 *  LOAD_DUMP
 * ============================================================================
 */

/* altname: the file, as in save_state() (0 = SAVE/LOAD, SAVESTATE_AUTO). */
void load_dump(int altname)
{
#if 0
    UNUSED(altname);
    jzp_printf("Loading and saving dumps currently disabled.\n");
#else
    FILE *f;
    int addr, i, k;
	unsigned short data;
	char phase[8];
    memset(phase, 0, sizeof(phase));

    f = fopen(savestate_path(altname),"rb");
    if (!f)
    {
        perror("fopen(\"dump.sav\", \"r\")");
        jzp_printf("couldn't open dump.sav.\n");
        gfx_osd_message("NO SAVE STATE", intv.grom_img);

		return;
    }

    /* -------------------------------------------------------------------- */
    /*  Check the header before touching the machine.                       */
    /* -------------------------------------------------------------------- */
    {
        savestate_hdr_t hdr;
        const char *err = NULL, *osd = NULL;
        long fsize;

        fseek(f, 0, SEEK_END);
        fsize = ftell(f);
        fseek(f, 0, SEEK_SET);

        if (fread(&hdr, sizeof(hdr), 1, f) != 1 ||
            memcmp(hdr.magic, SAVESTATE_MAGIC, sizeof(hdr.magic)))
        {
            err = "not a save state of this jzIntv (older format?)";
            osd = "LOAD REFUSED: OLD FORMAT";
        } else if (hdr.version != SAVESTATE_VERSION)
        {
            err = "save state of another format version";
            osd = "LOAD REFUSED: OTHER VERSION";
        } else if (hdr.rom_crc != savestate_rom_crc())
        {
            err = "save state of another game";
            osd = "LOAD REFUSED: OTHER GAME";
        } else if (fsize < 0 || (unsigned long)fsize != hdr.size)
        {
            err = "save state cut short or damaged";
            osd = "LOAD REFUSED: DAMAGED FILE";
        }

        if (err)
        {
            jzp_printf("Load refused: %s: %s\n", savestate_path(altname), err);
            gfx_osd_message(osd, intv.grom_img);
            fclose(f);
            return;
        }
    }

    /* Capture CURRENT machine time before loading, to rebase the state onto it. */
    const uint64_t t0_now = intv.intv->periph.now;

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase);//1

    fread(&intv.cp1600.periph.addr_base, sizeof(intv.cp1600.periph.addr_base), 1, f);
    fread(&intv.cp1600.periph.addr_mask, sizeof(intv.cp1600.periph.addr_mask), 1, f);
    fread(&intv.cp1600.periph.now, sizeof(intv.cp1600.periph.now), 1, f);
    fread(&intv.cp1600.periph.min_tick, sizeof(intv.cp1600.periph.min_tick), 1, f);
    fread(&intv.cp1600.periph.max_tick, sizeof(intv.cp1600.periph.max_tick), 1, f);
    fread(&intv.cp1600.periph.next_tick, sizeof(intv.cp1600.periph.next_tick), 1, f);

    fread(&intv.cp1600.snoop.addr_base, sizeof(intv.cp1600.snoop.addr_base), 1, f);
    fread(&intv.cp1600.snoop.addr_mask, sizeof(intv.cp1600.snoop.addr_mask), 1, f);
    fread(&intv.cp1600.snoop.now, sizeof(intv.cp1600.snoop.now), 1, f);
    fread(&intv.cp1600.snoop.min_tick, sizeof(intv.cp1600.snoop.min_tick), 1, f);
    fread(&intv.cp1600.snoop.max_tick, sizeof(intv.cp1600.snoop.max_tick), 1, f);
    fread(&intv.cp1600.snoop.next_tick, sizeof(intv.cp1600.snoop.next_tick), 1, f);

    fread(&intv.cp1600.tot_cycle, sizeof(intv.cp1600.tot_cycle), 1, f);
    fread(&intv.cp1600.tot_instr, sizeof(intv.cp1600.tot_instr), 1, f);
    fread(&intv.cp1600.tot_cache, sizeof(intv.cp1600.tot_cache), 1, f);
    fread(&intv.cp1600.tot_noncache, sizeof(intv.cp1600.tot_noncache), 1, f);

    for (i = 0; i <= 7; i++)
    {
        fread(&intv.cp1600.r[i], sizeof(intv.cp1600.r[i]), 1, f);
    }

    fread(&intv.cp1600.S, sizeof(intv.cp1600.S), 1, f);
    fread(&intv.cp1600.C, sizeof(intv.cp1600.C), 1, f);
    fread(&intv.cp1600.O, sizeof(intv.cp1600.O), 1, f);
    fread(&intv.cp1600.Z, sizeof(intv.cp1600.Z), 1, f);
    fread(&intv.cp1600.I, sizeof(intv.cp1600.I), 1, f);
    fread(&intv.cp1600.D, sizeof(intv.cp1600.D), 1, f);

    fread(&intv.cp1600.intr, sizeof(intv.cp1600.intr), 1, f);

    /* Interrupt/bus request queue - POD part only (skip fn pointers). */
    fread(&intv.cp1600.req_q.horizon, sizeof(intv.cp1600.req_q.horizon), 1, f);
    fread(intv.cp1600.req_q.req,      sizeof(intv.cp1600.req_q.req),      1, f);
    fread(&intv.cp1600.req_q.wr,      sizeof(intv.cp1600.req_q.wr),       1, f);
    fread(&intv.cp1600.req_q.rd,      sizeof(intv.cp1600.req_q.rd),       1, f);

    /* jzIntvImGui: the queue of the file, put back after the memory (below) */
    const req_q_t loaded_req_q = intv.cp1600.req_q;

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //2

//  fread(&intv.cp1600.req_bus.intrq, sizeof(intv.cp1600.req_bus.intrq), 1, f);
//  fread(&intv.cp1600.req_bus.intrq_until, sizeof(intv.cp1600.req_bus.intrq_until), 1, f);
//  fread(&intv.cp1600.req_bus.busrq_until, sizeof(intv.cp1600.req_bus.busrq_until), 1, f);
//  fread(&intv.cp1600.req_bus.next_intrq, sizeof(intv.cp1600.req_bus.next_intrq), 1, f);
//  fread(&intv.cp1600.req_bus.next_busrq, sizeof(intv.cp1600.req_bus.next_busrq), 1, f);
//  fread(&intv.cp1600.req_bus.intak, sizeof(intv.cp1600.req_bus.intak), 1, f);
//  fread(&intv.cp1600.req_bus.busak, sizeof(intv.cp1600.req_bus.busak), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //3

    fread(&intv.cp1600.oldpc, sizeof(intv.cp1600.oldpc), 1, f);
    fread(&intv.cp1600.ext, sizeof(intv.cp1600.ext), 1, f);
    fread(&intv.cp1600.int_vec, sizeof(intv.cp1600.int_vec), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //4

    for (i = 0; i < 1 << (CP1600_MEMSIZE-CP1600_DECODE_PAGE - 5); i++)
    {
        fread(&intv.cp1600.cacheable[i], sizeof(intv.cp1600.cacheable[i]), 1, f);
    }

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //5

//  fread(&intv.cp1600.instr_tick_per, sizeof(intv.cp1600.instr_tick_per), 1, f);

	for (addr = 0; addr <= 0xFFFF; addr++)
	{
        fread(&data, sizeof(data), 1, f);
        if (addr > 0x40)
        {
            periph_write(AS_PERIPH(intv.intv), AS_PERIPH(intv.intv),
                               addr, data);
        }
	}

    /* jzIntvImGui: these writes reach the STIC too ($41-$7F, the aliases   */
    /* of its registers, the BTAB in System RAM, the GRAM), and every STIC  */
    /* write simulates the STIC up to now: it could queue the requests of a */
    /* frame of the machine before the load into the queue just loaded,     */
    /* then moved by jzintv_time_shift() with the loaded times (a queue in  */
    /* the past: the CPU stopped for ever; or an INTRQ that doesn't match:  */
    /* assert in stic_do_req_ack).  The STIC state is read below; the queue */
    /* of the file is put back.                                             */
    intv.cp1600.req_q = loaded_req_q;

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //6

    fread(&intv.stic.stic_cr.addr_base, sizeof(intv.stic.stic_cr.addr_base), 1, f);
    fread(&intv.stic.stic_cr.addr_mask, sizeof(intv.stic.stic_cr.addr_mask), 1, f);
    fread(&intv.stic.stic_cr.now, sizeof(intv.stic.stic_cr.now), 1, f);
    fread(&intv.stic.stic_cr.min_tick, sizeof(intv.stic.stic_cr.min_tick), 1, f);
    fread(&intv.stic.stic_cr.max_tick, sizeof(intv.stic.stic_cr.max_tick), 1, f);
    fread(&intv.stic.stic_cr.next_tick, sizeof(intv.stic.stic_cr.next_tick), 1, f);

    fread(&intv.stic.snoop_btab.addr_base, sizeof(intv.stic.snoop_btab.addr_base), 1, f);
    fread(&intv.stic.snoop_btab.addr_mask, sizeof(intv.stic.snoop_btab.addr_mask), 1, f);
    fread(&intv.stic.snoop_btab.now, sizeof(intv.stic.snoop_btab.now), 1, f);
    fread(&intv.stic.snoop_btab.min_tick, sizeof(intv.stic.snoop_btab.min_tick), 1, f);
    fread(&intv.stic.snoop_btab.max_tick, sizeof(intv.stic.snoop_btab.max_tick), 1, f);
    fread(&intv.stic.snoop_btab.next_tick, sizeof(intv.stic.snoop_btab.next_tick), 1, f);

    fread(&intv.stic.snoop_gram.addr_base, sizeof(intv.stic.snoop_gram.addr_base), 1, f);
    fread(&intv.stic.snoop_gram.addr_mask, sizeof(intv.stic.snoop_gram.addr_mask), 1, f);
    fread(&intv.stic.snoop_gram.now, sizeof(intv.stic.snoop_gram.now), 1, f);
    fread(&intv.stic.snoop_gram.min_tick, sizeof(intv.stic.snoop_gram.min_tick), 1, f);
    fread(&intv.stic.snoop_gram.max_tick, sizeof(intv.stic.snoop_gram.max_tick), 1, f);
    fread(&intv.stic.snoop_gram.next_tick, sizeof(intv.stic.snoop_gram.next_tick), 1, f);

//  fread(&intv.stic.req_bus->intrq, sizeof(intv.stic.req_bus->intrq), 1, f);
//  fread(&intv.stic.req_bus->intrq_until, sizeof(intv.stic.req_bus->intrq_until), 1, f);
//  fread(&intv.stic.req_bus->busrq_until, sizeof(intv.stic.req_bus->busrq_until), 1, f);
//  fread(&intv.stic.req_bus->next_intrq, sizeof(intv.stic.req_bus->next_intrq), 1, f);
//  fread(&intv.stic.req_bus->next_busrq, sizeof(intv.stic.req_bus->next_busrq), 1, f);
//  fread(&intv.stic.req_bus->intak, sizeof(intv.stic.req_bus->intak), 1, f);
//  fread(&intv.stic.req_bus->busak, sizeof(intv.stic.req_bus->busak), 1, f);

//  fread(&intv.stic.cp_row, sizeof(intv.stic.cp_row), 1, f);
    fread(&intv.stic.prev_vid_enable, sizeof(intv.stic.prev_vid_enable), 1, f);
    fread(&intv.stic.vid_enable, sizeof(intv.stic.vid_enable), 1, f);
    fread(&intv.stic.mode, sizeof(intv.stic.mode), 1, f);

    fread(&intv.stic.p_mode, sizeof(intv.stic.p_mode), 1, f);
    fread(&intv.stic.bt_dirty, sizeof(intv.stic.bt_dirty), 1, f);
    fread(&intv.stic.gr_dirty, sizeof(intv.stic.gr_dirty), 1, f);
    fread(&intv.stic.ob_dirty, sizeof(intv.stic.ob_dirty), 1, f);
    fread(&intv.stic.rand_mem, sizeof(intv.stic.rand_mem), 1, f);

    fread(&intv.stic.pal, sizeof(intv.stic.pal), 1, f);
    fread(&intv.stic.drop_frame, sizeof(intv.stic.drop_frame), 1, f);
    fread(&intv.stic.gmem_accessible, sizeof(intv.stic.gmem_accessible), 1, f);
    fread(&intv.stic.stic_accessible, sizeof(intv.stic.stic_accessible), 1, f);
    /* frame-timing anchors: WERE MISSING -> caused stic_generate_reqs assert */
    fread(&intv.stic.eff_cycle,         sizeof(intv.stic.eff_cycle),         1, f);
    fread(&intv.stic.vid_enable_cutoff, sizeof(intv.stic.vid_enable_cutoff), 1, f);
    fread(&intv.stic.next_frame_render, sizeof(intv.stic.next_frame_render), 1, f);
    fread(&intv.stic.last_frame_intrq,  sizeof(intv.stic.last_frame_intrq),  1, f);
    fread(&intv.stic.next_frame_intrq,  sizeof(intv.stic.next_frame_intrq),  1, f);
//  fread(&intv.stic.next_irq, sizeof(intv.stic.next_irq), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //7

//  fread(&intv.stic.phase, sizeof(intv.stic.phase), 1, f);
//  fread(&intv.stic.next_phase, sizeof(intv.stic.next_phase), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //8

    for (i=0; i<0x40; i++) {
        fread(&intv.stic.raw[i], sizeof(intv.stic.raw[i]), 1, f);
    }

    for (i=0; i<0x140 * 8; i++) {
        fread(&intv.stic.gmem[i], sizeof(intv.stic.gmem[i]), 1, f);
    }

//  fread(&intv.stic.fifo_ptr, sizeof(intv.stic.fifo_ptr), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //8a

    for (i=0; i<240; i++) {
        fread(&intv.stic.btab_sr[i], sizeof(intv.stic.btab_sr[i]), 1, f);
    }
    for (i=0; i<240; i++) {
        fread(&intv.stic.btab[i], sizeof(intv.stic.btab[i]), 1, f);
    }
    for (i=0; i<12; i++) {
        fread(&intv.stic.last_bg[i], sizeof(intv.stic.last_bg[i]), 1, f);
    }

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //8b

    fread(&intv.stic.time, sizeof(intv.stic.time), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //8c

    for (i=0; i<240*8; i++) {
        fread(&intv.stic.bt_bmp[i], sizeof(intv.stic.bt_bmp[i]), 1, f);
    }
    for (i=0; i<16*16  / 8; i++) {
        fread(&intv.stic.mob_img[i], sizeof(intv.stic.mob_img[i]), 1, f);
    }
    for (i=0; i<8; i++) {
        for (k=0; k<16; k++) {
            fread(&intv.stic.mob_bmp[i][k], sizeof(intv.stic.mob_bmp[i][k]), 1, f);
        }
    }
    for (i=0; i<192*224 / 8; i++) {
        fread(&intv.stic.mpl_img[i], sizeof(intv.stic.mpl_img[i]), 1, f);
    }
    for (i=0; i<192*224 /32; i++) {
        fread(&intv.stic.mpl_vsb[i], sizeof(intv.stic.mpl_vsb[i]), 1, f);
    }
    for (i=0; i<192*224 /32; i++) {
        fread(&intv.stic.mpl_pri[i], sizeof(intv.stic.mpl_pri[i]), 1, f);
    }
    for (i=0; i<192*112 / 8; i++) {
        fread(&intv.stic.xbt_img[i], sizeof(intv.stic.xbt_img[i]), 1, f);
    }
    for (i=0; i<192*112 /32; i++) {
        fread(&intv.stic.xbt_bmp[i], sizeof(intv.stic.xbt_bmp[i]), 1, f);
    }
    for (i=0; i<192*224 / 8; i++) {
        fread(&intv.stic.image[i], sizeof(intv.stic.image[i]), 1, f);
    }

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //8d

    for (i=0; i<8; i++) {
        for (k=0; k<4; k++) {
            fread(&intv.stic.gfx->bbox[i][k], sizeof(intv.stic.gfx->bbox[i][k]), 1, f);
        }
    }

    fread(&intv.stic.gfx->dirty, sizeof(intv.stic.gfx->dirty), 1, f);
    fread(&intv.stic.gfx->drop_frame, sizeof(intv.stic.gfx->drop_frame), 1, f);
    fread(&intv.stic.gfx->dropped_frames, sizeof(intv.stic.gfx->dropped_frames), 1, f);
    fread(&intv.stic.gfx->tot_frames, sizeof(intv.stic.gfx->tot_frames), 1, f);
    fread(&intv.stic.gfx->tot_dropped_frames, sizeof(intv.stic.gfx->tot_dropped_frames), 1, f);

    fread(&intv.stic.gfx->b_color, sizeof(intv.stic.gfx->b_color), 1, f);
    fread(&intv.stic.gfx->b_dirty, sizeof(intv.stic.gfx->b_dirty), 1, f);
    fread(&intv.stic.gfx->x_blank, sizeof(intv.stic.gfx->x_blank), 1, f);
    fread(&intv.stic.gfx->y_blank, sizeof(intv.stic.gfx->y_blank), 1, f);
    fread(&intv.stic.gfx->x_delay, sizeof(intv.stic.gfx->x_delay), 1, f);
    fread(&intv.stic.gfx->y_delay, sizeof(intv.stic.gfx->y_delay), 1, f);
    fread(&intv.stic.gfx->debug_blank, sizeof(intv.stic.gfx->debug_blank), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //9

    fread(&intv.stic.gfx->periph.addr_base, sizeof(intv.stic.gfx->periph.addr_base), 1, f);
    fread(&intv.stic.gfx->periph.addr_mask, sizeof(intv.stic.gfx->periph.addr_mask), 1, f);
    fread(&intv.stic.gfx->periph.now, sizeof(intv.stic.gfx->periph.now), 1, f);
    fread(&intv.stic.gfx->periph.min_tick, sizeof(intv.stic.gfx->periph.min_tick), 1, f);
    fread(&intv.stic.gfx->periph.max_tick, sizeof(intv.stic.gfx->periph.max_tick), 1, f);
    fread(&intv.stic.gfx->periph.next_tick, sizeof(intv.stic.gfx->periph.next_tick), 1, f);

    fread(&intv.stic.gfx->periph.next_tick, sizeof(intv.stic.gfx->periph.next_tick), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //9

#if 0
	for (k=0; k<32; k++) {
        fread(&intv.exec.banksw[k], sizeof(intv.exec.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.exec2.banksw[k], sizeof(intv.exec2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.sys_ram.banksw[k], sizeof(intv.sys_ram.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.sys_ram2.banksw[k], sizeof(intv.sys_ram2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.scr_ram.banksw[k], sizeof(intv.scr_ram.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.glt_ram.banksw[k], sizeof(intv.glt_ram.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.game0.banksw[k], sizeof(intv.game0.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.game1.banksw[k], sizeof(intv.game1.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.game2.banksw[k], sizeof(intv.game2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.ecs0.banksw[k], sizeof(intv.ecs0.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.ecs1.banksw[k], sizeof(intv.ecs1.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.ecs2.banksw[k], sizeof(intv.ecs2.banksw[k]), 1, f);
	}
	for (k=0; k<32; k++) {
        fread(&intv.ecs_ram.banksw[k], sizeof(intv.ecs_ram.banksw[k]), 1, f);
	}
#endif

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //10

	for (k=0; k<4096 + 256; k++) {
        fread(&intv.exec_img[k], sizeof(intv.exec_img[k]), 1, f);
	}
	for (k=0; k<2048; k++) {
        fread(&intv.grom_img[k], sizeof(intv.grom_img[k]), 1, f);
	}
	for (k=0; k<4096 * 3; k++) {
        fread(&intv.ecs_img[k], sizeof(intv.ecs_img[k]), 1, f);
	}

    /* ECS ROM paging (bank-switch) state - restored last so it overrides any  */
    /* side effect of the 64K poke-back.                                       */
    fread(&intv.ecs.rom[0].page_sel, sizeof(intv.ecs.rom[0].page_sel), 1, f);
    fread(&intv.ecs.rom[1].page_sel, sizeof(intv.ecs.rom[1].page_sel), 1, f);
    fread(&intv.ecs.rom[2].page_sel, sizeof(intv.ecs.rom[2].page_sel), 1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //1v

    /* Intellivoice (SP0256) speech-chip state - mirror of save_state.  POD     */
    /* only; periph/audio buffers/pointers untouched (kept on current timeline).*/
    fread(&intv.ivoice.filt,      sizeof(intv.ivoice.filt),      1, f);
    fread(&intv.ivoice.silent,    sizeof(intv.ivoice.silent),    1, f);
    fread(&intv.ivoice.lrq,       sizeof(intv.ivoice.lrq),       1, f);
    fread(&intv.ivoice.ald,       sizeof(intv.ivoice.ald),       1, f);
    fread(&intv.ivoice.pc,        sizeof(intv.ivoice.pc),        1, f);
    fread(&intv.ivoice.stack,     sizeof(intv.ivoice.stack),     1, f);
    fread(&intv.ivoice.fifo_sel,  sizeof(intv.ivoice.fifo_sel),  1, f);
    fread(&intv.ivoice.halted,    sizeof(intv.ivoice.halted),    1, f);
    fread(&intv.ivoice.mode,      sizeof(intv.ivoice.mode),      1, f);
    fread(&intv.ivoice.page,      sizeof(intv.ivoice.page),      1, f);
    fread(&intv.ivoice.fifo_head, sizeof(intv.ivoice.fifo_head), 1, f);
    fread(&intv.ivoice.fifo_tail, sizeof(intv.ivoice.fifo_tail), 1, f);
    fread(&intv.ivoice.fifo_bitp, sizeof(intv.ivoice.fifo_bitp), 1, f);
    fread(intv.ivoice.fifo,       sizeof(intv.ivoice.fifo),      1, f);

	fread(phase, sizeof(phase)-1, 1, f);
	jzp_printf("phase read: %s\n", phase); //10


    // Get periph's notion of 'now'
    fread(&intv.intv->periph.now, sizeof(intv.intv->periph.now), 1, f);

    fclose(f);

    /* TIME NORMALIZATION: intv.intv->periph.now currently holds T0_saved (the
     * master time when the state was saved, just read from file).  Rebase the
     * entire loaded state onto the current timeline (t0_now) so no subsystem
     * has to catch up -- this kills the post-load freeze/desync, in-session
     * AND across a fresh process (exit to ES / re-enter). */
    jzintv_time_shift((int64_t)(t0_now - intv.intv->periph.now));

	/* save_state(1);  // debug verification dump - disabled */

    // Force display refreshes everywhere
    stic_resync(&(intv.stic));
    gfx_resync(&(intv.gfx));

    // Force time to resync
    speed_resync(&(intv.speed));

	jzp_printf("load ended\n");
    gfx_osd_message("STATE LOADED", intv.grom_img);
#endif
}

/* jzIntvImGui: the app goes in background (see autosave_requested): the    */
/* state in <crc>.auto.sav, without on-screen message; the app is told only */
/* if the whole file was written.                                           */
static void autosave(void)
{
    autosave_requested = 0;
    jzp_printf("\nAutomatic save (the app goes in background).\n");
    if (save_state(SAVESTATE_AUTO) == 0)
        autosave_written(savestate_path(SAVESTATE_AUTO));
    else
        remove(savestate_path(SAVESTATE_AUTO));
}

/* jzIntvImGui: the game Android closed in background is resumed: its       */
/* automatic save is loaded (or refused, with the usual message), then it   */
/* is deleted.                                                              */
static void resume_autosave(void)
{
    jzintvimgui_resume_state = 0;
    jzp_printf("\nResuming the game: loading the automatic save.\n");
    load_dump(SAVESTATE_AUTO);
    remove(savestate_path(SAVESTATE_AUTO));
}

/* jzIntvImGui 3.0.5: the words of the actions toggled by each press        */
/* (cfg/mapping.c: ONSCREEN_* ; 3.0.6: TURBO), for event.c (a key held down */
/* does not repeat them)                                                    */
extern bool jzintvimgui_is_toggle_word(const void *word);   /* event.c      */
bool jzintvimgui_is_toggle_word(const void *word)
{
    return word == (const void *)&intv.do_onscreen ||
           word == (const void *)&intv.do_turbo;
}

/* jzIntvImGui 3.0.6: TURBO (cfg/mapping.c): the game as fast as the device */
/* can, without sound, until the next press. The three things that keep the */
/* game at its speed: the clock (speed.c), the sound (it waits for the room */
/* in its buffers) and the display (it waits for the screen: at most 60     */
/* frames a second are shown). The game itself does not know anything of it.*/
int jzintvimgui_turbo = 0;          /* The on-screen button is lit with it  */

static void set_turbo(bool on)
{
    if (intv.rate_ctl <= 0.0)       /* -r0: there is no limit to turn off   */
        return;

    jzintvimgui_turbo = on;
    speed_turbo(&(intv.speed), on);
    snd_turbo(&(intv.snd), on, intv.rate_ctl);
    gfx_skip_extra_set(&(intv.gfx),
                       on || (intv.gfx_flags & GFX_SKIP_EXTRA) != 0);

    jzp_printf("\nTurbo %s.\n", on ? "on" : "off");
    gfx_osd_turbo(on, intv.grom_img);   /* "TURBO" as long as it is on      */
}

static const char *const osd_top[] =
{
    "  ##    #    #    ##      ##  ",
    " ####   #    #   ####    #### ",
    "##  ##  #    #  ##  ##  ##  ##",
    "#    #  #    #  #    #  #    #",
    "#       #    #  #   ##       #",
    "#       ######  #  ###     ## ",
    "#       ######  # ## #     ## ",
    "#       #    #  ###  #       #",
    "#       #    #  ##   #       #",
    "#    #  #    #  #    #  #    #",
    "##  ##  #    #  ##  ##  ##  ##",
    " ####   #    #   ####    #### ",
    "  ##    #    #    ##      ##  ",
    0
};

static const char *const osd_bot[] =
{
    "#     #  #    # #######  #####",
    "##   ##  #    # #######  #####",
    "##   ##  #    #    #     #    ",
    "### ###  #    #    #     #    ",
    "# ### #  #    #    #     #    ",
    "# ### #  #    #    #     #### ",
    "#  #  #  #    #    #     #### ",
    "#     #  #    #    #     #    ",
    "#     #  #    #    #     #    ",
    "#     #  #    #    #     #    ",
    "#     #  ##  ##    #     #    ",
    "#     #  ######    #     #####",
    "#     #   ####     #     #####",
    0
};

/* ======================================================================== */
/*  PUT_OSD_BITS -- Just a bit of fun.                                      */
/* ======================================================================== */
static void put_osd_bits(uint8_t *dst, const char * const *src, int color)
{
    for (int i = 0; src[i]; ++i)
        for (int j = 0; src[i][j]; ++j)
            if (src[i][j] == '#')
                dst[i*160 + j] = color;
}

/* ======================================================================== */
/*  FAKE_OSD     -- Just a bit of fun.                                      */
/* ======================================================================== */
static void fake_osd(uint8_t *disp, uint32_t rnd)
{
    int ofs = 0;

    if ((rnd & 0x0F) == 0)
        ofs += (rnd & 0x20) ? -160 : +160;

    if ((rnd & 0xAA8000) == 0)
        ofs += (rnd & 0x2000000) ? -1 : 1;

    put_osd_bits(disp + 16*160 + 120 + ofs, osd_top, 14);  // Yellow-Green
    put_osd_bits(disp + 170*160 + 120 + ofs, osd_bot, 14);
}

#ifdef JZINTV_SPRINT
#ifdef ADD_JZINTV_MENU
/* ======================================================================== */
/*  SPRINT IN-GAME POPUP  --  helpers for the Sprint-only pause menu.        */
/*  (Load/Save/Reset/Quit/Resume; see jzintv.h, event_sdl.c, gfx_sdl2.c.)    */
/* ======================================================================== */
#include <unistd.h>                     /* access()                          */
#include "jzintv.h"

void force_pause(int on) { intv.do_pause = on ? PAUSE_ON : PAUSE_OFF; }
void force_reset(void)   { intv.do_reset = 2; }
void force_save(void)    { intv.do_dump  = 1; }   /* main loop -> save_state() */
void force_load(void)    { intv.do_load  = 1; }   /* main loop -> load_dump()  */

int savestate_exists(void)
{
    return access(savestate_path(0), F_OK) == 0;
}

const void *sprint_keypad_word(int digit)
{
    return (digit >= 0 && digit <= 17) ? (const void *)&intv.pad0.l[digit] : NULL;
}

int popup_menu(popup_item_t *items, int max)
{
    int n = 0;
    if (savestate_exists() && n < max) items[n++] = PU_LOAD;  /* only if .sav  */
    if (n < max) items[n++] = PU_SAVE;
    if (n < max) items[n++] = PU_RESUME;
    if (n < max) items[n++] = PU_RESET;
    if (n < max) items[n++] = PU_QUIT;
    return n;
}

const char *popup_label(popup_item_t item)
{
    switch (item)
    {
        case PU_LOAD:   return "Load";
        case PU_SAVE:   return "Save";
        case PU_RESET:  return "Reset";
        case PU_QUIT:   return "Quit";
        case PU_RESUME: return "Resume";
    }
    return "";
}
#endif /* ADD_JZINTV_MENU */
#endif /* JZINTV_SPRINT */

/* ======================================================================== */
/*  This program is free software; you can redistribute it and/or modify    */
/*  it under the terms of the GNU General Public License as published by    */
/*  the Free Software Foundation; either version 2 of the License, or       */
/*  (at your option) any later version.                                     */
/*                                                                          */
/*  This program is distributed in the hope that it will be useful,         */
/*  but WITHOUT ANY WARRANTY; without even the implied warranty of          */
/*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU       */
/*  General Public License for more details.                                */
/*                                                                          */
/*  You should have received a copy of the GNU General Public License along */
/*  with this program; if not, write to the Free Software Foundation, Inc., */
/*  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.             */
/* ======================================================================== */
/*                 Copyright (c) 1998-2020, Joseph Zbiciak                  */
/* ======================================================================== */
