# SPDX-License-Identifier: GPL-3.0-only
main_SOURCES := main.c mode.c tweaks.c
include $(or $(SDK),$(error set SDK to the RepriseOS RVX SDK))/rv.mk
