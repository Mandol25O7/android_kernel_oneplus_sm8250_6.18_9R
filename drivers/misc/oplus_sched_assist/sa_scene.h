/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _OPLUS_SA_SCENE_H
#define _OPLUS_SA_SCENE_H

#include <linux/errno.h>
#include <linux/types.h>

/*
 * Bits 0..6: launch, slide, camera, animation start, animation, input,
 * and launcher SI. Bit 7 selects addition instead of removal.
 */
#define OPLUS_SA_SCENE_SET		(1U << 7)
#define OPLUS_SA_SCENE_MASK		(OPLUS_SA_SCENE_SET - 1)
#define OPLUS_SA_SCENE_INPUT_MAX	(OPLUS_SA_SCENE_SET | OPLUS_SA_SCENE_MASK)
#define OPLUS_SA_SCENE_INPUT_LEN	4

/* Parse a decimal value with an optional final newline. */
static inline int oplus_sa_scene_parse(const char *buf, size_t len, u32 *value)
{
	size_t i;
	u32 parsed = 0;

	if (!buf || !value || !len || len > OPLUS_SA_SCENE_INPUT_LEN)
		return -EINVAL;
	if (buf[len - 1] == '\n')
		len--;
	if (!len || len > 3)
		return -EINVAL;

	for (i = 0; i < len; i++) {
		if (buf[i] < '0' || buf[i] > '9')
			return -EINVAL;
		parsed = parsed * 10 + (buf[i] - '0');
		if (parsed > OPLUS_SA_SCENE_INPUT_MAX)
			return -ERANGE;
	}
	*value = parsed;
	return 0;
}

/* Zero clears all scenes. SET by itself is an empty addition. */
static inline u32 oplus_sa_scene_transition(u32 old_scene, u32 input)
{
	if (!input)
		return 0;
	if (input & OPLUS_SA_SCENE_SET)
		return old_scene | (input & OPLUS_SA_SCENE_MASK);
	return old_scene & ~input;
}

#endif /* _OPLUS_SA_SCENE_H */
