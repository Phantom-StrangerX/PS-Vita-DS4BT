#include "ds4_sdp.h"

#include <string.h>

#include "ds4.h"

typedef struct {
	uint8_t *out;
	size_t size, used;
	int overflow;
} Writer;

static void put(Writer *w, const uint8_t *data, size_t n)
{
	if (w->used + n > w->size) {
		w->overflow = 1;
		return;
	}
	memcpy(w->out + w->used, data, n);
	w->used += n;
}

/* Appends one attribute: [size][id hi][id lo][value...]. */
static void attr(Writer *w, uint16_t id, const uint8_t *value, size_t n)
{
	if (n + 3 > 255) {
		w->overflow = 1;
		return;
	}
	uint8_t head[3] = { (uint8_t)(n + 3), (uint8_t)(id >> 8), (uint8_t)id };
	put(w, head, sizeof(head));
	put(w, value, n);
}

#define ATTR(w, id, ...) do { \
	static const uint8_t v_[] = { __VA_ARGS__ }; \
	attr((w), (id), v_, sizeof(v_)); \
} while (0)

static void hid_record(Writer *w)
{
	size_t start = w->used;
	uint8_t size_placeholder = 0;
	put(w, &size_placeholder, 1);

	ATTR(w, 0x0000, 0x0A, 0x00, 0x01, 0x00, 0x11);          /* handle */
	ATTR(w, 0x0001, 0x35, 0x03, 0x19, 0x11, 0x24);          /* class: HID */
	ATTR(w, 0x0004, 0x35, 0x0D,                             /* L2CAP 0x11, HIDP */
		0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x00, 0x11,
		0x35, 0x03, 0x19, 0x00, 0x11);
	ATTR(w, 0x0005, 0x35, 0x03, 0x19, 0x10, 0x02);          /* public browse */
	ATTR(w, 0x0009, 0x35, 0x08, 0x35, 0x06,                 /* HID profile 1.1 */
		0x19, 0x11, 0x24, 0x09, 0x01, 0x01);
	ATTR(w, 0x000D, 0x35, 0x0F, 0x35, 0x0D,                 /* L2CAP 0x13, HIDP */
		0x35, 0x06, 0x19, 0x01, 0x00, 0x09, 0x00, 0x13,
		0x35, 0x03, 0x19, 0x00, 0x11);
	ATTR(w, 0x0201, 0x09, 0x01, 0x11);                      /* parser 1.11 */
	ATTR(w, 0x0202, 0x08, 0x08);                            /* subclass: gamepad */
	ATTR(w, 0x0203, 0x08, 0x00);                            /* country: none */
	ATTR(w, 0x0204, 0x28, 0x01);                            /* virtual cable */
	ATTR(w, 0x0205, 0x28, 0x01);                            /* reconnect initiate */

	/* HIDDescriptorList: seq { seq { uint8 0x22, string <descriptor> } } */
	{
		size_t d = ds4_hid_report_descriptor_size;
		uint8_t value[255];
		size_t n = 0;
		if (d + 8 > sizeof(value)) {
			w->overflow = 1;
			return;
		}
		value[n++] = 0x35; value[n++] = (uint8_t)(d + 6);
		value[n++] = 0x35; value[n++] = (uint8_t)(d + 4);
		value[n++] = 0x08; value[n++] = 0x22;
		value[n++] = 0x25; value[n++] = (uint8_t)d;
		memcpy(value + n, ds4_hid_report_descriptor, d);
		attr(w, 0x0206, value, n + d);
	}

	ATTR(w, 0x0207, 0x35, 0x08, 0x35, 0x06,                 /* LANGID en-US */
		0x09, 0x04, 0x09, 0x09, 0x01, 0x00);
	ATTR(w, 0x0209, 0x28, 0x01);                            /* battery power */
	ATTR(w, 0x020A, 0x28, 0x01);                            /* remote wake */
	ATTR(w, 0x020C, 0x09, 0x0C, 0x80);                      /* supervision timeout */
	ATTR(w, 0x020D, 0x28, 0x00);                            /* normally connectable */
	ATTR(w, 0x020E, 0x28, 0x00);                            /* boot device */

	size_t total = w->used - start;
	if (total > 255 || w->overflow) {
		w->overflow = 1;
		return;
	}
	w->out[start] = (uint8_t)total;
}

/* A harmless record whose only job is to make sizes tile the patch region. */
static void padding_record(Writer *w, size_t total)
{
	static const char text[] = "DS4 padding record..........................";
	/* size byte + handle attr (8) + class attr (8) = 17; name attr is 5 + n. */
	if (total < 17 || total > 255 || (total > 17 && total < 22) ||
	    total - 22 > sizeof(text) - 1) {
		w->overflow = 1;
		return;
	}
	uint8_t size = (uint8_t)total;
	put(w, &size, 1);
	ATTR(w, 0x0000, 0x0A, 0x00, 0x01, 0x00, 0x12);
	ATTR(w, 0x0001, 0x35, 0x03, 0x19, 0xFF, 0xFF);
	if (total > 17) {
		size_t n = total - 22;
		uint8_t value[2 + sizeof(text)];
		value[0] = 0x25;
		value[1] = (uint8_t)n;
		memcpy(value + 2, text, n);
		attr(w, 0x0100, value, 2 + n);
	}
}

size_t ds4_build_sdp_records(uint8_t *out, size_t size)
{
	Writer w = { out, size, 0, 0 };
	memset(out, 0, size);
	hid_record(&w);
	if (!w.overflow)
		padding_record(&w, size - w.used);
	if (w.overflow || w.used != size || !ds4_sdp_records_valid(out, size)) {
		memset(out, 0, size);
		return 0;
	}
	return size;
}

int ds4_sdp_records_valid(const uint8_t *data, size_t size)
{
	size_t record = 0;
	while (record < size) {
		size_t record_size = data[record];
		size_t a = record + 1;
		if (record_size < 4 || record_size > size - record)
			return 0;
		while (a < record + record_size) {
			size_t attribute_size = data[a];
			if (attribute_size < 4 ||
			    attribute_size > record + record_size - a)
				return 0;
			a += attribute_size;
		}
		if (a != record + record_size)
			return 0;
		record += record_size;
	}
	return record == size;
}

void ds4_build_eir(uint8_t eir[DS4_EIR_SIZE])
{
	static const char name[] = DS4_LOCAL_NAME;
	size_t n = sizeof(name) - 1;
	memset(eir, 0, DS4_EIR_SIZE);
	eir[0] = (uint8_t)(n + 1);
	eir[1] = 0x09;                  /* complete local name */
	memcpy(eir + 2, name, n);
	eir[2 + n] = 0x03;
	eir[3 + n] = 0x03;              /* complete list of 16-bit UUIDs */
	eir[4 + n] = 0x24;
	eir[5 + n] = 0x11;              /* HID 0x1124 */
}
