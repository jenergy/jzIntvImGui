#ifndef JZINTV_H_
#define JZINTV_H_

#ifdef JZINTV_SPRINT
#ifdef ADD_JZINTV_MENU
/* ======================================================================== */
/*  Sprint-only in-game popup menu: Load / Save / Reset / Quit / Resume.     */
/*  Compiled ONLY when building for the Intellivision Sprint                 */
/*  (-DADD_JZINTV_MENU, set in Makefile.sprint).  Implemented in jzintv.c and */
/*  used by event_sdl.c (input) and gfx_sdl2.c (drawing).                    */
/* ======================================================================== */
typedef enum
{
    PU_LOAD, PU_SAVE, PU_RESET, PU_QUIT, PU_RESUME
} popup_item_t;

void        force_pause(int on);    /*  on != 0 -> pause, on == 0 -> resume. */
void        force_reset(void);
void        force_save(void);       /*  triggers save_state() in main loop.  */
void        force_load(void);       /*  triggers load_dump()  in main loop.  */
int         savestate_exists(void); /*  1 if the current .sav file exists.   */

/*  Build the (dynamic) menu into items[]; returns the number of entries.    */
/*  "Load" is included only when a matching .sav file exists.                */
int         popup_menu(popup_item_t *items, int max);
const char *popup_label(popup_item_t item);

/*  Address of controller 0's left-keypad event word for digit 1..9 (the     */
/*  same word the keymap writes for PD0L_KP<digit>).  Lets event.c match a    */
/*  resolved event to a keypad digit without pulling in all of cfg.h.         */
const void *sprint_keypad_word(int digit);
#endif /* ADD_JZINTV_MENU */
#endif /* JZINTV_SPRINT */

#endif /* JZINTV_H_ */
