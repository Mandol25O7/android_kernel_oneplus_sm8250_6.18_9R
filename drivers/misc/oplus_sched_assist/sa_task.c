// SPDX-License-Identifier: GPL-2.0-only
#include <linux/sched/task.h>
#include <linux/sched/signal.h>

#include "sa_task.h"
#include "sa_ux.h"

/*
 * Reserve the final two task OEM words for the UX mask and its exec ID.
 * dup_task_struct() clears this array. No pointer, PID lookup table or
 * callback survives the task. Never use the mask without checking its ID.
 */
enum {
	SA_UX_STATE = 4,
	SA_UX_EXEC_ID = 5,
};

static_assert(ARRAY_SIZE(((struct task_struct *)0)->android_oem_data1) > SA_UX_EXEC_ID);

/* Caller holds a task reference. Serialize both sources with task_lock(). */
long sa_task_ux(struct task_struct *task, bool app, bool write, u32 value)
{
	u64 *data = task->android_oem_data1;
	u32 state = 0;
	int ret;

	ret = down_read_killable(&task->signal->exec_update_lock);
	if (ret)
		return ret;

	task_lock(task);
	if (!pid_alive(task) || !task->mm ||
	    (task->flags & (PF_KTHREAD | PF_EXITING))) {
		ret = -ESRCH;
		goto out;
	}

	if (data[SA_UX_EXEC_ID] == task->self_exec_id)
		state = data[SA_UX_STATE];
	if (write) {
		ret = sa_ux_update(state, value, app, &state);
		if (ret)
			goto out;
		data[SA_UX_STATE] = state;
		data[SA_UX_EXEC_ID] = task->self_exec_id;
	}
	ret = state;
out:
	task_unlock(task);
	up_read(&task->signal->exec_update_lock);
	return ret;
}
