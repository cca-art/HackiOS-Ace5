/*
 * The OnePlus 12 driver asks for fw/<name> out of a packed image; on this tree
 * the same files sit in /fw of the mounted root, so read them from there.
 */
#include <sys/param.h>
#include <kern/thread.h>
#include <kern/clock.h>
#include <sys/vnode.h>
#include <sys/vnode_internal.h>
#include <sys/namei.h>
#include <sys/uio.h>
#include <sys/fcntl.h>
#include <sys/malloc.h>
#include <mach/mach_types.h>
#include <sys/macan_firmware.h>

extern void IOSleep(unsigned int);

static const uint8_t *
read_root_file(const char *path, uint64_t *size)
{
	vfs_context_t context = vfs_context_kernel();
	vnode_t vnode = NULLVP;
	struct vnode_attr attributes;
	uint8_t *data;
	int left = 0, error;

	if (rootvnode == NULLVP) {
		return NULL;
	}
	if (vnode_lookup(path, 0, &vnode, context) != 0) {
		return NULL;
	}
	VATTR_INIT(&attributes);
	VATTR_WANTED(&attributes, va_data_size);
	if (vnode_getattr(vnode, &attributes, context) != 0 || attributes.va_data_size == 0) {
		vnode_put(vnode);
		return NULL;
	}
	data = kalloc_data(attributes.va_data_size, Z_WAITOK);
	if (data == NULL) {
		vnode_put(vnode);
		return NULL;
	}
	error = vn_rdwr(UIO_READ, vnode, (caddr_t)data, (int)attributes.va_data_size, 0, UIO_SYSSPACE, 0,
	    vfs_context_ucred(context), &left, vfs_context_proc(context));
	vnode_put(vnode);
	if (error != 0 || left != 0) {
		kfree_data(data, attributes.va_data_size);
		return NULL;
	}
	if (size != NULL) {
		*size = attributes.va_data_size;
	}
	if (data == NULL) {
		printf("waffle: %s: not found after the wait (root %s)\n", path,
		    rootvnode != NULLVP ? "mounted" : "absent");
	}
	return data;
}

const uint8_t *
macan_image_file(const char *directory, const char *name, uint64_t *size)
{
	char path[MAXPATHLEN];
	const uint8_t *data = NULL;

	snprintf(path, sizeof(path), "/%s/%s", directory, name);
	/* The bring-up starts from bsd_init, before the ramdisk is mounted. */
	for (int attempt = 0; attempt < 600; attempt++) {
		if (rootvnode != NULLVP && (data = read_root_file(path, size)) != NULL) {
			break;
		}
		IOSleep(200);
	}
	if (data == NULL) {
		printf("waffle: %s: not found after the wait (root %s)\n", path,
		    rootvnode != NULLVP ? "mounted" : "absent");
	}
	return data;
}

/* macan_lx.c asks the platform layer whether a feature is wanted; nothing is. */
uint32_t
redwood_wifi_option(const char *name)
{
	(void)name;
	return 0;
}

/* The driver's own log buffer lives in the OnePlus 12 tree's macan_lx.c; here the
 * kernel log already carries the same lines, so these are no-ops. */
void
redwood_lx_keep(const char *text)
{
	(void)text;
}

void
redwood_lx_replay(void)
{
}
