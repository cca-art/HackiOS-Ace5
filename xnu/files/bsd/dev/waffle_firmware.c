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

/* The native redwood_wifi.c calls these; that path is not the one in use here. */
int
redwood_lx_prepare(void)
{
	return 0;
}

int
redwood_lx_start(void)
{
	return 6;                       /* ENXIO: ath12k is the driver on this build */
}

void
redwood_lx_stop(void)
{
}

void
redwood_lx_net_early(void)
{
}
