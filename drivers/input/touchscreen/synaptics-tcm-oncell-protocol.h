/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _SYNA_TCM_ONCELL_PROTOCOL_H
#define _SYNA_TCM_ONCELL_PROTOCOL_H

#define S3908_MAX_CONTACTS 10

/* TouchComm report interpreter opcodes for black-screen LPWG gestures. */
#define TCM_TOUCH_GESTURE_ID		16
#define TCM_TOUCH_GESTURE_INFO		198
#define TCM_TOUCH_GESTURE_COORDINATE	199

/* Minimum payload bytes for the negotiated LPWG gesture report:
 * id(1) + extra_info(6) + 6*(x16, y16)(24) = 31 bytes.
 */
#define S3908_GESTURE_REPORT_MIN_LEN	31

/* Raw Synaptics TCM LPWG firmware gesture IDs. */
#define S3908_LPWG_DTAP			0x01
#define S3908_LPWG_SWIPE		0x02
#define S3908_LPWG_TRIANGLE		0x03
#define S3908_LPWG_CIRCLE		0x04
#define S3908_LPWG_VEE			0x05
#define S3908_LPWG_HEART		0x07
#define S3908_LPWG_SINGLE_TAP		0x10
#define S3908_LPWG_M_UNICODE		0x6d
#define S3908_LPWG_S_UNICODE		0x73
#define S3908_LPWG_W_UNICODE		0x77
#define S3908_LPWG_TOUCH_HOLD_DOWN	0x80
#define S3908_LPWG_TOUCH_HOLD_UP	0x81

/* Oplus /proc/touchpanel/coordinate gesture type ABI values. */
enum s3908_gesture_type {
	S3908_GESTURE_UNKNOWN = 0,
	S3908_GESTURE_DOUBLE_TAP = 1,
	S3908_GESTURE_UP_VEE = 2,
	S3908_GESTURE_DOWN_VEE = 3,
	S3908_GESTURE_LEFT_VEE = 4,
	S3908_GESTURE_RIGHT_VEE = 5,
	S3908_GESTURE_CIRCLE = 6,
	S3908_GESTURE_DOUBLE_SWIPE = 7,
	S3908_GESTURE_LEFT2RIGHT_SWIPE = 8,
	S3908_GESTURE_RIGHT2LEFT_SWIPE = 9,
	S3908_GESTURE_UP2DOWN_SWIPE = 10,
	S3908_GESTURE_DOWN2UP_SWIPE = 11,
	S3908_GESTURE_M = 12,
	S3908_GESTURE_W = 13,
	S3908_GESTURE_FP_DOWN = 14,
	S3908_GESTURE_FP_UP = 15,
	S3908_GESTURE_SINGLE_TAP = 16,
	S3908_GESTURE_HEART = 17,
	S3908_GESTURE_S = 18,
};

struct s3908_contact {
	u16 x, y;
	u8 slot, classification;
};

struct s3908_gesture_point {
	u16 x;
	u16 y;
};

struct s3908_gesture {
	u8 raw_id;
	enum s3908_gesture_type type;
	u8 clockwise;
	struct s3908_gesture_point points[6];
};

/* Decode the explicitly negotiated report: count8 + {index4, class4, x16,
 * y16}. Validate the whole frame before touching input state.
 */
static inline int s3908_decode_contacts(const u8 *data, unsigned int len,
		unsigned int max_objects, u16 max_x, u16 max_y,
		struct s3908_contact *contacts)
{
	unsigned int i, count, used = 0;

	if (!len)
		return -EPROTO;
	count = data[0];
	if (count > max_objects || count > S3908_MAX_CONTACTS || len != 1 + count * 5)
		return -EPROTO;
	for (i = 0; i < count; i++) {
		const u8 *p = data + 1 + i * 5;
		struct s3908_contact *c = &contacts[i];

		c->slot = p[0] & 0xf;
		c->classification = p[0] >> 4;
		c->x = get_unaligned_le16(p + 1);
		c->y = get_unaligned_le16(p + 3);
		if (c->slot >= max_objects || c->slot >= S3908_MAX_CONTACTS ||
		    (used & (1U << c->slot)) || c->x > max_x || c->y > max_y)
			return -EPROTO;
		used |= 1U << c->slot;
	}
	return count;
}

/* Decode the negotiated LPWG gesture report:
 * id8 + extra_info[6] + 6 * {x16, y16}.
 * Returns 1 when a supported gesture is decoded, 0 when idle/unknown,
 * or -EPROTO if the payload is truncated.
 */
static inline int s3908_decode_gesture(const u8 *data, unsigned int len,
		struct s3908_gesture *gesture)
{
	const u8 *info, *pts;
	unsigned int i;

	if (len < S3908_GESTURE_REPORT_MIN_LEN)
		return -EPROTO;

	memset(gesture, 0, sizeof(*gesture));
	gesture->raw_id = data[0];
	gesture->clockwise = 2;
	info = data + 1;
	pts = data + 7;

	switch (gesture->raw_id) {
	case S3908_LPWG_DTAP:
		gesture->type = S3908_GESTURE_DOUBLE_TAP;
		break;
	case S3908_LPWG_CIRCLE:
		gesture->type = S3908_GESTURE_CIRCLE;
		if (info[2] == 0x10)
			gesture->clockwise = 1;
		else if (info[2] == 0x20)
			gesture->clockwise = 0;
		break;
	case S3908_LPWG_SWIPE:
		switch (info[4]) {
		case 0x41:
			gesture->type = S3908_GESTURE_LEFT2RIGHT_SWIPE;
			break;
		case 0x42:
			gesture->type = S3908_GESTURE_RIGHT2LEFT_SWIPE;
			break;
		case 0x44:
			gesture->type = S3908_GESTURE_UP2DOWN_SWIPE;
			break;
		case 0x48:
			gesture->type = S3908_GESTURE_DOWN2UP_SWIPE;
			break;
		case 0x81:
		case 0x82:
		case 0x84:
		case 0x88:
			gesture->type = S3908_GESTURE_DOUBLE_SWIPE;
			break;
		default:
			gesture->type = S3908_GESTURE_UNKNOWN;
			break;
		}
		break;
	case S3908_LPWG_M_UNICODE:
		gesture->type = S3908_GESTURE_M;
		break;
	case S3908_LPWG_W_UNICODE:
		gesture->type = S3908_GESTURE_W;
		break;
	case S3908_LPWG_VEE:
		switch (info[2]) {
		case 0x02:
			gesture->type = S3908_GESTURE_UP_VEE;
			break;
		case 0x01:
			gesture->type = S3908_GESTURE_DOWN_VEE;
			break;
		case 0x08:
			gesture->type = S3908_GESTURE_LEFT_VEE;
			break;
		case 0x04:
			gesture->type = S3908_GESTURE_RIGHT_VEE;
			break;
		default:
			gesture->type = S3908_GESTURE_UNKNOWN;
			break;
		}
		break;
	case S3908_LPWG_TOUCH_HOLD_DOWN:
		gesture->type = S3908_GESTURE_FP_DOWN;
		break;
	case S3908_LPWG_TOUCH_HOLD_UP:
		gesture->type = S3908_GESTURE_FP_UP;
		break;
	case S3908_LPWG_HEART:
		gesture->type = S3908_GESTURE_HEART;
		if (info[2] == 0x10)
			gesture->clockwise = 1;
		else if (info[2] == 0x20)
			gesture->clockwise = 0;
		break;
	case S3908_LPWG_SINGLE_TAP:
		gesture->type = S3908_GESTURE_SINGLE_TAP;
		break;
	case S3908_LPWG_S_UNICODE:
		gesture->type = S3908_GESTURE_S;
		break;
	default:
		gesture->type = S3908_GESTURE_UNKNOWN;
		return 0;
	}

	if (gesture->type == S3908_GESTURE_UNKNOWN)
		return 0;

	for (i = 0; i < 6; i++) {
		gesture->points[i].x = get_unaligned_le16(pts + i * 4);
		gesture->points[i].y = get_unaligned_le16(pts + i * 4 + 2);
	}
	if (gesture->type == S3908_GESTURE_DOUBLE_TAP ||
	    gesture->type == S3908_GESTURE_SINGLE_TAP) {
		gesture->points[0].x = get_unaligned_le16(info);
		gesture->points[0].y = get_unaligned_le16(info + 2);
	}

	return 1;
}
#endif
