/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _OPLUS_SA_TASK_H
#define _OPLUS_SA_TASK_H

#include <linux/types.h>

struct proc_dir_entry;
struct task_struct;

long sa_task_ux(struct task_struct *task, bool app, bool write, u32 value);
int sa_ux_proc_init(struct proc_dir_entry *parent);

#endif /* _OPLUS_SA_TASK_H */
