/*
 * hello_nc — L4 homework: out-of-tree kernel module.
 *
 * Greets by name: the greeting comes from the 'name' module parameter,
 * set at load time (modprobe -r name=nc), not compiled in.
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

static char *name = "world";
module_param(name, charp, 0644);
MODULE_PARM_DESC(name, "Name to greet (string, shown under /sys/module/hello_nc/parameters/name)");

static int __init hello_init(void)
{
	pr_info("Hello, %s! (hello_nc loaded)\n", name);
	return 0;
}

static void __exit hello_exit(void)
{
	pr_info("Goodbye, %s! (hello_nc unloaded)\n", name);
}

module_init(hello_init);
module_exit(hello_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("nc");
MODULE_DESCRIPTION("L4 homework: greet me by name at load time");
