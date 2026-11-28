/*
 * Builds the Bluetooth identity a Windows host reads before it loads its
 * DualShock 4 driver: the HID service record (with our report descriptor),
 * and the Extended Inquiry Response.
 *
 * Output is in SceBt's private SDP database format on 3.60, which the
 * kernel plugin writes over the Vita's own audio service records:
 *   record    = [u8 total size incl. this byte] attribute...
 *   attribute = [u8 total size incl. this byte] [u16 id, big endian]
 *               [SDP data element]
 * Sizes are single bytes, so a record can never exceed 255 bytes.
 */
#ifndef DS4_SDP_H
#define DS4_SDP_H

#include <stddef.h>
#include <stdint.h>

#define DS4_EIR_SIZE 240

/* Fills exactly `size` bytes with the HID record followed by a padding record
 * that keeps the database walkable. Returns `size`, or 0 if it can't fit. */
size_t ds4_build_sdp_records(uint8_t *out, size_t size);

/* Same walk SceBt does: every record and attribute size must tile exactly. */
int ds4_sdp_records_valid(const uint8_t *data, size_t size);

/* Extended Inquiry Response: complete local name + HID service UUID. */
void ds4_build_eir(uint8_t eir[DS4_EIR_SIZE]);

#endif
