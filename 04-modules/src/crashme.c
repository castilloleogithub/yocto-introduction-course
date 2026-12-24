/*
 * crashme — L4 homework checkpoint 5: a module whose only job is to
 * take the kernel down when it loads. DO NOT add to any boot config.
 *
 * A store through a pointer to an unmapped address: the fault is real
 * (volatile defeats the compiler's "this is NULL, delete the store").
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

static int __init crash_init(void)
{
	volatile int *bad = (volatile int *)0x10;   /* low address: never mapped */

	pr_info("crashme: about to write through a bogus pointer...\n");
	*bad = 0xdead;                              /* -> data abort, kernel oops */

	/* not reached */
	pr_info("crashme: still alive?!\n");
	return 0;
}

static void __exit crash_exit(void)
{
	pr_info("crashme: exiting\n");
}

module_init(crash_init);
module_exit(crash_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("nc");
MODULE_DESCRIPTION("L4 homework: deliberate kernel crash on load (manual insmod ONLY)");
