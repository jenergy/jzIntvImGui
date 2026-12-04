/*
 * ============================================================================
 *  Title:    Event Handling Driver for both SDL1 and SDL2
 *  Author:   J. Zbiciak
 * ============================================================================
 *  This is the platform-specific driver for SDL 1.2.x and SDL 2.x
 *  The SDL1 and SDL2 specific pieces are in event_sdl1.c and event_sdl2.c.
 * ============================================================================
 */

#include "config.h"
#include "sdl_jzintv.h"
#include "event/event_tbl.h"
#include "event/event_plat.h"
#include "event/event_sdl_pvt.h"
#include "joy/joy.h"
#include "joy/joy_sdl.h"
#include "mouse/mouse.h"
#include "plat/plat.h"
#ifdef JZINTV_SPRINT
#ifdef ADD_JZINTV_MENU
#include "jzintv.h"
int popup_state = 0;   /* 0 = closed, 1 = open.  Sprint-only in-game menu.   */
#endif /* ADD_JZINTV_MENU */
#endif /* JZINTV_SPRINT */

/* TODO:  Migrate Enscripten support to SDL2. */
#if defined(__EMSCRIPTEN__)
# define SDL_EventState(x,y) ((void)(x), (void)(y))
#endif

/* ======================================================================== */
/*  Some very minor platform-specific tweaks.                               */
/* ======================================================================== */
#if SDL_VERSION_ATLEAST(2, 0, 0)
# define WINDOW_EVENT_CATEGORY SDL_WINDOWEVENT
#else
# define WINDOW_EVENT_CATEGORY SDL_ACTIVEEVENT
#endif

typedef struct event_sdl_pvt
{
    bool mouse_enabled;
} event_sdl_pvt_t;

/* ======================================================================== */
/*  jzIntvImGui: hooks of the GUI (on-screen controls, pause, back key...)  */
/* ======================================================================== */
extern bool consume_special_event(int map, SDL_Event *event);
extern bool check_pause_event(SDL_Event *event, const event_num_t event_num[2],
                              bool may_combo);
extern int  get_current_map(evt_pvt_t *const pvt);
extern int  jzintv_autosave_pending(void);    /* jzintv.c */

/* The event core of the running game (NULL when no game is running), so   */
/* the GUI can queue events into it.                                        */
static evt_pvt_t *evt_pvt_inner = NULL;

void event_enqueue_custom(int press_status, const char *ev_name)
{
    if (evt_pvt_inner == NULL || ev_name == NULL)
        return;

    const int ev_num = event_name_to_num(ev_name);
    if (ev_num < 0)
        return;

    event_enqueue(evt_pvt_inner, press_status == SDL_KEYUP ? EV_UP : EV_DOWN,
                  (event_num_t)ev_num);
}

/* ======================================================================== */
/*  EVENT_PLAT_INIT  -- Initializes the SDL1 Event subsystem.               */
/* ======================================================================== */
int event_plat_init(
    const bool       enable_mouse,  /*  Enable mouse events?                */
    evt_pvt_t *const evt_pvt,       /*  Event core private ptr, if needed.  */
    void     **const ptr_plat_pvt   /*  Our allocated private struct.       */
)
{
    SDL_Event dummy;

    UNUSED(evt_pvt);

    /* -------------------------------------------------------------------- */
    /*  Set up our "private" structure.                                     */
    /* -------------------------------------------------------------------- */
    event_sdl_pvt_t *plat_pvt = CALLOC(event_sdl_pvt_t, 1);

    if (!plat_pvt)
    {
        fprintf(stderr, "event_sdl1: Unable to allocate private state.\n");
        return -1;
    }

    *ptr_plat_pvt = plat_pvt;
    evt_pvt_inner = evt_pvt;        /* jzIntvImGui */

    /* -------------------------------------------------------------------- */
    /*  Set up SDL to filter out the events we're NOT interested in...      */
    /* -------------------------------------------------------------------- */
    if (!enable_mouse)
    {
        SDL_EventState(SDL_MOUSEMOTION,         SDL_IGNORE);
        SDL_EventState(SDL_MOUSEBUTTONDOWN,     SDL_IGNORE);
        SDL_EventState(SDL_MOUSEBUTTONUP,       SDL_IGNORE);
    } else
    {
        plat_pvt->mouse_enabled = true;
        SDL_EventState(SDL_MOUSEMOTION,         SDL_ENABLE);
        SDL_EventState(SDL_MOUSEBUTTONDOWN,     SDL_ENABLE);
        SDL_EventState(SDL_MOUSEBUTTONUP,       SDL_ENABLE);
    }
    SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE);

    /* -------------------------------------------------------------------- */
    /*  ...and leave us only with the events we ARE interested in.          */
    /* -------------------------------------------------------------------- */
    const int enable_joy_events = PLAT_WII ? SDL_IGNORE : SDL_ENABLE;
    SDL_EventState(WINDOW_EVENT_CATEGORY,   SDL_ENABLE);
    SDL_EventState(SDL_KEYDOWN,             SDL_ENABLE);
    SDL_EventState(SDL_KEYUP,               SDL_ENABLE);
    SDL_EventState(SDL_QUIT,                SDL_ENABLE);
    SDL_EventState(SDL_JOYAXISMOTION,       enable_joy_events);
    SDL_EventState(SDL_JOYHATMOTION,        enable_joy_events);
    SDL_EventState(SDL_JOYBUTTONDOWN,       enable_joy_events);
    SDL_EventState(SDL_JOYBUTTONUP,         enable_joy_events);
    SDL_EventState(SDL_JOYBALLMOTION,       enable_joy_events);
    SDL_JoystickEventState(enable_joy_events);

    /* -------------------------------------------------------------------- */
    /*  Drain the event queue right now to clear any initial events.        */
    /* -------------------------------------------------------------------- */
    while (SDL_PollEvent(&dummy))
        ;

    /* -------------------------------------------------------------------- */
    /*  Done!                                                               */
    /* -------------------------------------------------------------------- */
    return 0;
}

/* ======================================================================== */
/*  EVENT_PLAT_DTOR  -- Tear down the event engine.                         */
/* ======================================================================== */
void event_plat_dtor(void *const plat_pvt)
{
    evt_pvt_inner = NULL;           /* jzIntvImGui: no game, no events */
    if (plat_pvt) free(plat_pvt);
    joy_dtor();
}

/* ======================================================================== */
/*  EVENT_PLAT_PUMP  -- Pump the event engine before the full tick starts.  */
/* ======================================================================== */
void event_plat_pump(evt_pvt_t *const evt_pvt, void *const void_plat_pvt)
{
    UNUSED(evt_pvt);
    UNUSED(void_plat_pvt);

    SDL_PumpEvents();
}

/* ======================================================================== */
/*  EVENT_PLAT_TICK  -- Performs the bulk of the tick cycle.                */
/*                                                                          */
/*  Returns true if we need to cork events, typically due to a combo.       */
/* ======================================================================== */
bool event_plat_tick(evt_pvt_t *const evt_pvt, void *const void_plat_pvt)
{
    const event_sdl_pvt_t *const plat_pvt = (event_sdl_pvt_t*)void_plat_pvt;
    SDL_Event    event;

    /* -------------------------------------------------------------------- */
    /*  Now, process all pending events.                                    */
    /* -------------------------------------------------------------------- */
    getWiiJoyEvents();
    /* jzIntvImGui: while the automatic save of an app going in background  */
    /* is pending (jzintv.c), the events stay in the SDL queue: on Android  */
    /* SDL stops this thread only after SDL_APP_DIDENTERBACKGROUND has been */
    /* read, so the main loop saves first.                                  */
    while (event_queue_has_room(evt_pvt, 4) && !jzintv_autosave_pending() &&
           SDL_PollEvent(&event))
    {
#ifdef JZINTV_SPRINT
#ifdef ADD_JZINTV_MENU
        /* ---- Sprint in-game menu: while it is open, keyboard drives it. -- */
        if (popup_state && (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP))
        {
            if (event.type == SDL_KEYDOWN)
            {
                const event_num_t en = event_sdl_translate_key(&event);
                popup_item_t items[8];
                const int nitems = popup_menu(items, 8);
                /* Resolve the pressed input through the game's own keymap to   */
                /* the Intellivision keypad digit it drives, then select that   */
                /* menu item.  Nothing is hard-coded here: item N is chosen by  */
                /* whatever key/button is mapped to keypad "N" in the game, so  */
                /* the menu reads the keypad exactly as the game does.          */
                const int digit = event_keypad_digit(evt_pvt, en);
                const int sel   = (digit >= 1 && digit <= nitems) ? digit - 1 : -1;
                if (sel >= 0 && sel < nitems)
                {
                    switch (items[sel])
                    {
                        case PU_LOAD:   force_load();  break;
                        case PU_SAVE:   force_save();  break;
                        case PU_RESET:  force_reset(); break;
                        case PU_QUIT:   event_enqueue(evt_pvt, EV_DOWN, EVENT_QUIT);
                                        break;
                        case PU_RESUME: break;
                    }
                    force_pause(0);         /* resume the emulator */
                    popup_state = 0;        /* close the menu      */
                }
            }
            continue;                       /* swallow keyboard while menu up  */
        }
#endif /* ADD_JZINTV_MENU */
#endif /* JZINTV_SPRINT */
        /* jzIntvImGui: the GUI may take the event for itself */
        if (consume_special_event(get_current_map(evt_pvt), &event))
            continue;
        event_num_t send_event_num[2] = { EVENT_IGNORE, EVENT_IGNORE };

        switch (event.type)
        {
            /* ------------------------------------------------------------ */
            /*  Handle keypresses and releases by sending the decoded       */
            /*  keysym value as event #.                                    */
            /* ------------------------------------------------------------ */
            case SDL_KEYDOWN:
            case SDL_KEYUP:
            {
                const event_updn_t event_updn =
                    event.type == SDL_KEYUP ? EV_UP : EV_DOWN;

                const event_num_t event_num = event_sdl_translate_key(&event);

#ifdef JZINTV_SPRINT
#ifdef ADD_JZINTV_MENU
                /* F1 opens the Sprint in-game menu (and pauses emulation). */
                if (event.type == SDL_KEYDOWN && event_num == EVENT_F1
                    && !popup_state)
                {
                    popup_state = 1;
                    force_pause(1);
                    break;
                }
#endif /* ADD_JZINTV_MENU */
#endif /* JZINTV_SPRINT */
                /* jzIntvImGui 3.0.5: a key held down is repeated by SDL: */
                /* an ONSCREEN_* action shows / hides once per press      */
                if (event.type == SDL_KEYDOWN && event.key.repeat &&
                    event_is_onscreen_action(evt_pvt, event_num))
                    continue;

                /* jzIntvImGui: pause is handled by the GUI */
                send_event_num[0] = event_num;
                if (check_pause_event(&event, send_event_num, false))
                    continue;

                if (event_enqueue_check_combo(evt_pvt, event_updn, event_num))
                    return true;

                break;
            }

            /* ------------------------------------------------------------ */
            /*  Outsource all the joystick event decoding...                */
            /* ------------------------------------------------------------ */
            case SDL_JOYAXISMOTION:
            case SDL_JOYHATMOTION:
            case SDL_JOYBUTTONDOWN:
            case SDL_JOYBUTTONUP:
            {
                event_updn_t event_updn[2] = { EV_DOWN, EV_DOWN };
                event_num_t  event_num[2] = { EVENT_IGNORE, EVENT_IGNORE };

                const bool may_combo =
                    joy_decode_event(&event, event_updn, event_num);

                assert(!may_combo || event_num[1] == EVENT_IGNORE);

                /* jzIntvImGui: pause is handled by the GUI */
                send_event_num[0] = event_num[0];
                send_event_num[1] = event_num[1];
                if (check_pause_event(&event, send_event_num, may_combo))
                    continue;

                if (may_combo)
                {
                    if (event_enqueue_check_combo(
                            evt_pvt, event_updn[0], event_num[0]))
                        return true;
                } else
                {
                    event_enqueue(evt_pvt, event_updn[0], event_num[0]);
                    event_enqueue(evt_pvt, event_updn[1], event_num[1]);
                }
                break;
            }

            /* ------------------------------------------------------------ */
            /*  Outsource all mouse event decoding...                       */
            /* ------------------------------------------------------------ */
            case SDL_MOUSEMOTION:
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
            {
                if (plat_pvt->mouse_enabled)
                {
                    event_updn_t event_updn[2] = { EV_DOWN, EV_DOWN };
                    event_num_t  event_num[2] = { EVENT_IGNORE, EVENT_IGNORE };

                    mouse_decode_event(&event, event_updn, event_num);

                    event_enqueue(evt_pvt, event_updn[0], event_num[0]);
                    event_enqueue(evt_pvt, event_updn[1], event_num[1]);
                }
                break;
            }

            /* ------------------------------------------------------------ */
            /*  And finally, handle the QUIT event.                         */
            /* ------------------------------------------------------------ */
            case SDL_QUIT:
            {
                event_enqueue(evt_pvt, EV_DOWN, EVENT_QUIT);
                break;
            }

            /* ------------------------------------------------------------ */
            /*  If it's unhandled, pass down to the SDL-version specific    */
            /*  handlers to see if they understand it.                      */
            /* ------------------------------------------------------------ */
            default:
            {
                /* If this returns 'true', that means it queued a combo. */
                if (event_sdl_unhandled_event(evt_pvt, &event))
                    return true;
                break;
            }
        }
    }

    return false;  /* did not need to cork. */
}

/* ======================================================================== */
/*  EVENT_PLAT_TICK_LATE -- Performs deferred tick cycle tasks, after we    */
/*                          have drained our internal event queue.          */
/*                                                                          */
/*  Currently this is only used by SDL's experimental mouse processing.     */
/*  Not sure if this is really necessary.                                   */
/* ======================================================================== */
void event_plat_tick_late(evt_pvt_t *const evt_pvt, void *const void_plat_pvt)
{
    const event_sdl_pvt_t *const plat_pvt = (event_sdl_pvt_t*)void_plat_pvt;

    /* -------------------------------------------------------------------- */
    /*  If the mouse is enabled, see if we need to do any delayed events.   */
    /* -------------------------------------------------------------------- */
    if (plat_pvt->mouse_enabled)
    {
        event_updn_t event_updn = EV_DOWN;
        event_num_t  event_num = EVENT_IGNORE;

        mouse_pump(&event_updn, &event_num);
        event_enqueue(evt_pvt, event_updn, event_num);
    }
}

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
