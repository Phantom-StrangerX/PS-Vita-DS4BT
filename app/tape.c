#include "tape.h"

#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/sysmem.h>

#include "gif.h"

static char names[TAPE_MAX_FILES][64];
static int name_count;
static int current;               /* 0 = reels, n = names[n - 1] */
static int loaded;                /* a GIF is on the canvas */
static Gif gif;
static uint8_t *file_buf;
static uint32_t *canvas_buf, *saved_buf;
static uint8_t *index_buf;
static uint32_t next_due;
static int have_due;

static void *alloc(const char *name, uint32_t size)
{
	size = (size + 0xFFFu) & ~0xFFFu;
	SceUID uid = sceKernelAllocMemBlock(name, SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
		size, NULL);
	void *base = 0;
	if (uid < 0 || sceKernelGetMemBlockBase(uid, &base) < 0)
		return 0;
	return base;
}

static char lower(char c)
{
	return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

static int name_cmp(const char *a, const char *b)
{
	while (*a && lower(*a) == lower(*b)) {
		a++;
		b++;
	}
	return (unsigned char)lower(*a) - (unsigned char)lower(*b);
}

static int str_eq(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return *a == *b;
}

static int is_gif_name(const char *s)
{
	int n = 0;
	while (s[n])
		n++;
	return n > 4 && s[n - 4] == '.' && lower(s[n - 3]) == 'g' &&
		lower(s[n - 2]) == 'i' && lower(s[n - 1]) == 'f' && s[0] != '.';
}

static void scan(void)
{
	name_count = 0;
	SceUID d = sceIoDopen(TAPE_DIR);
	if (d < 0)
		return;
	SceIoDirent e;
	while (name_count < TAPE_MAX_FILES && sceIoDread(d, &e) > 0) {
		if (!is_gif_name(e.d_name))
			continue;
		int n = 0;
		while (e.d_name[n])
			n++;
		if (n >= (int)sizeof(names[0]))
			continue;       /* name too long to show anyway */
		/* insertion sort, case-insensitive */
		int at = name_count;
		while (at > 0 && name_cmp(names[at - 1], e.d_name) > 0) {
			for (int i = 0; i < (int)sizeof(names[0]); i++)
				names[at][i] = names[at - 1][i];
			at--;
		}
		for (int i = 0; i <= n; i++)
			names[at][i] = e.d_name[i];
		name_count++;
	}
	sceIoDclose(d);
}

static int find(const char *name)
{
	for (int i = 0; i < name_count; i++)
		if (str_eq(names[i], name))
			return i + 1;
	return -1;
}

static int load(const char *name)
{
	if (!file_buf || !canvas_buf || !index_buf)
		return TAPE_ERR_NO_MEMORY;
	char path[128];
	int p = 0;
	for (const char *s = TAPE_DIR; *s; s++)
		path[p++] = *s;
	for (const char *s = name; *s && p < (int)sizeof(path) - 1; s++)
		path[p++] = *s;
	path[p] = 0;
	SceIoStat st;
	if (sceIoGetstat(path, &st) < 0)
		return TAPE_ERR_READ;
	if (st.st_size > TAPE_MAX_FILE_BYTES)
		return TAPE_ERR_FILE_TOO_BIG;
	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0)
		return TAPE_ERR_READ;
	uint32_t size = 0;
	while (size < (uint32_t)st.st_size) {
		int r = sceIoRead(fd, file_buf + size, (uint32_t)st.st_size - size);
		if (r <= 0)
			break;
		size += (uint32_t)r;
	}
	sceIoClose(fd);
	int r = gif_open(&gif, file_buf, size, TAPE_MAX_PIXELS);
	if (r)
		return r;
	gif_attach(&gif, canvas_buf, saved_buf, index_buf);
	uint32_t delay;
	r = gif_next_frame(&gif, &delay);
	if (r)
		return r;
	have_due = 0;
	next_due = delay;    /* first frame's delay, turned into a time later */
	return TAPE_OK;
}

int tape_show(int choice)
{
	loaded = 0;
	if (choice < 0 || choice > name_count)
		choice = 0;
	current = choice;
	if (!choice)
		return TAPE_OK;
	int r = load(names[choice - 1]);
	loaded = r == TAPE_OK;
	return r;
}

void tape_setup(void)
{
	file_buf = alloc("ds4bt_tape_file", TAPE_MAX_FILE_BYTES);
	canvas_buf = alloc("ds4bt_tape_canvas", TAPE_MAX_PIXELS * 4);
	saved_buf = alloc("ds4bt_tape_saved", TAPE_MAX_PIXELS * 4);
	index_buf = alloc("ds4bt_tape_index", TAPE_MAX_PIXELS);
	sceIoMkdir(TAPE_DIR, 0777);
	scan();

	char saved[64];
	int n = 0;
	SceUID fd = sceIoOpen(TAPE_CHOICE_FILE, SCE_O_RDONLY, 0);
	if (fd >= 0) {
		n = sceIoRead(fd, saved, sizeof(saved) - 1);
		sceIoClose(fd);
	}
	if (n < 0)
		n = 0;
	while (n > 0 && (saved[n - 1] == '\n' || saved[n - 1] == '\r'))
		n--;
	saved[n] = 0;

	if (n && str_eq(saved, "*REELS*")) {
		tape_show(0);
		return;
	}
	int choice = n ? find(saved) : -1;
	if (choice > 0 && tape_show(choice) == TAPE_OK)
		return;
	/* No usable saved choice: first GIF that loads, else the reels. */
	for (int i = 1; i <= name_count; i++)
		if (tape_show(i) == TAPE_OK)
			return;
	tape_show(0);
}

void tape_rescan(void)
{
	char keep[64];
	int had = current > 0;
	if (had)
		for (int i = 0; i < (int)sizeof(keep); i++)
			keep[i] = names[current - 1][i];
	scan();
	if (had) {
		int c = find(keep);
		if (c > 0) {
			current = c;
		} else {
			current = 0;
			loaded = 0;
		}
	}
}

int tape_choice_count(void)
{
	return name_count + 1;
}

const char *tape_choice_name(int choice)
{
	if (choice <= 0 || choice > name_count)
		return "REELS";
	return names[choice - 1];
}

int tape_current_choice(void)
{
	return current;
}

void tape_save(void)
{
	SceUID fd = sceIoOpen(TAPE_CHOICE_FILE,
		SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
	if (fd < 0)
		return;
	const char *s = current ? names[current - 1] : "*REELS*";
	int n = 0;
	while (s[n])
		n++;
	sceIoWrite(fd, s, n);
	sceIoClose(fd);
}

const uint32_t *tape_frame(uint32_t now_us, int *w, int *h)
{
	if (!loaded)
		return 0;
	if (!have_due) {
		next_due = now_us + next_due * 1000U;
		have_due = 1;
	}
	/* At most one decode per screen frame; if far behind, resync. */
	if ((int32_t)(now_us - next_due) >= 0) {
		uint32_t delay;
		if (gif_next_frame(&gif, &delay)) {
			loaded = 0;
			return 0;
		}
		next_due += delay * 1000U;
		if ((int32_t)(now_us - next_due) > 250000)
			next_due = now_us + delay * 1000U;
	}
	*w = gif.width;
	*h = gif.height;
	return canvas_buf;
}
