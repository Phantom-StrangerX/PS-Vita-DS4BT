/* The picture in the cassette window: animated GIFs from ux0:data/ds4bt/,
 * or the spinning reels when there are none. Choice 0 is always the reels. */
#ifndef APP_TAPE_H
#define APP_TAPE_H

#include <stdint.h>

#define TAPE_DIR "ux0:data/ds4bt/"
#define TAPE_CHOICE_FILE TAPE_DIR "tape.txt"
#define TAPE_MAX_FILES 48
#define TAPE_MAX_FILE_BYTES (8u << 20)
#define TAPE_MAX_PIXELS (1024u * 1024u)

enum {
	TAPE_OK = 0,
	TAPE_ERR_READ = -10,
	TAPE_ERR_FILE_TOO_BIG = -11,
	TAPE_ERR_NO_MEMORY = -12,
	/* plus GIF_ERR_* from gif.h */
};

/* Allocates buffers, creates the folder and shows the saved choice
 * (or the first GIF, or the reels). */
void tape_setup(void);
/* Re-reads the folder; keeps the current choice selected if still there. */
void tape_rescan(void);
int tape_choice_count(void);
const char *tape_choice_name(int choice);
int tape_current_choice(void);
/* Shows a choice. Returns TAPE_OK or an error; on error the reels show. */
int tape_show(int choice);
/* Remembers the current choice across restarts. */
void tape_save(void);
/* Advances the animation and returns the canvas, or NULL for the reels. */
const uint32_t *tape_frame(uint32_t now_us, int *w, int *h);

#endif
