# SPDX-License-Identifier: Apache-2.0

target_sources_ifdef(CONFIG_MONKEY_TEST
	app PRIVATE monkey_test.c
)

