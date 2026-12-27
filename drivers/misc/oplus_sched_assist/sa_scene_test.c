// SPDX-License-Identifier: GPL-2.0-only
#include <kunit/test.h>
#include <linux/module.h>

#include "sa_scene.h"

static void scene_parse_valid(struct kunit *test)
{
	char buf[6];
	unsigned int n;
	u32 input;
	int len;

	for (n = 0; n <= 255; n++) {
		len = scnprintf(buf, sizeof(buf), "%u\n", n);
		KUNIT_ASSERT_EQ(test, oplus_sa_scene_parse(buf, len, &input), 0);
		KUNIT_EXPECT_EQ(test, input, n);
		KUNIT_ASSERT_EQ(test, oplus_sa_scene_parse(buf, len - 1, &input), 0);
		KUNIT_EXPECT_EQ(test, input, n);
	}
}

static void scene_parse_invalid(struct kunit *test)
{
	static const struct {
		const char *buf;
		size_t len;
		int err;
	} cases[] = {
		{ "", 0, -EINVAL },
		{ "\n", 1, -EINVAL },
		{ "-1", 2, -EINVAL },
		{ "1\0", 2, -EINVAL },
		{ "1\n2", 3, -EINVAL },
		{ "1\n\n", 3, -EINVAL },
		{ "1x", 2, -EINVAL },
		{ "256", 3, -ERANGE },
		{ "999\n", 4, -ERANGE },
		{ "0123", 4, -EINVAL },
		{ "12345", 5, -EINVAL },
	};
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(cases); i++) {
		u32 input = 42;
		int ret;

		ret = oplus_sa_scene_parse(cases[i].buf, cases[i].len, &input);
		KUNIT_EXPECT_EQ_MSG(test, ret, cases[i].err, "case %u", i);
		KUNIT_EXPECT_EQ(test, input, 42U);
	}
}

static void scene_transitions(struct kunit *test)
{
	static const u32 commands[] = { 129, 130, 1, 130, 128, 0, 255, 127 };
	static const u32 expected[] = { 1, 3, 2, 2, 2, 0, 127, 0 };
	u32 scene = 0;
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(commands); i++) {
		scene = oplus_sa_scene_transition(scene, commands[i]);
		KUNIT_EXPECT_EQ_MSG(test, scene, expected[i], "step %u", i);
	}
}

static struct kunit_case scene_cases[] = {
	KUNIT_CASE(scene_parse_valid),
	KUNIT_CASE(scene_parse_invalid),
	KUNIT_CASE(scene_transitions),
	{}
};

static struct kunit_suite scene_suite = {
	.name = "oplus-sa-scene",
	.test_cases = scene_cases,
};
kunit_test_suite(scene_suite);

MODULE_LICENSE("GPL");
