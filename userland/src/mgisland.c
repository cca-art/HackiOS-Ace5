/*
 * mgisland: patch Apple's MobileGestalt cache so the system believes it runs on
 * an iPhone 14 Pro, which turns on the Dynamic Island (the same change the
 * jailbreak tool DynamicCow makes: ArtworkDeviceSubType 2436 -> 2556).
 *
 * Runs as root at boot. Waits for mobilegestaltd to write its cache, rewrites
 * the ArtworkDeviceSubType key inside CacheExtra, then restarts SpringBoard so
 * it reads the new cache.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/mount.h>
#include <limits.h>
#include <sys/types.h>
#include <unistd.h>

#define CACHE "/var/containers/Shared/SystemGroup/systemgroup.com.apple.mobilegestaltcache/Library/Caches/com.apple.MobileGestalt.plist"
#define EXTRA_KEY "oPeik/9e8lQWMszEjbPzng"
#define SUBTYPE_KEY "ArtworkDeviceSubType"
#define NEW_SUBTYPE 2796   /* iPhone 14 Pro Max: the subtype the loader's device tree carries */
#define WAIT_SECONDS 40

static int
springboard_pid(void)
{
	int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0 };
	size_t len = 0;
	if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0) return -1;
	struct kinfo_proc *procs = malloc(len);
	if (!procs) return -1;
	if (sysctl(mib, 4, procs, &len, NULL, 0) != 0) { free(procs); return -1; }
	int found = -1;
	size_t n = len / sizeof(*procs);
	for (size_t i = 0; i < n; i++) {
		if (strncmp(procs[i].kp_proc.p_comm, "SpringBoard", 11) == 0) {
			found = procs[i].kp_proc.p_pid;
			break;
		}
	}
	free(procs);
	return found;
}

static CFMutableDictionaryRef
load_plist(void)
{
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL,
	    (const UInt8 *)CACHE, strlen(CACHE), false);
	if (!url) return NULL;
	CFReadStreamRef stream = CFReadStreamCreateWithFile(NULL, url);
	CFRelease(url);
	if (!stream) return NULL;
	CFPropertyListRef plist = NULL;
	if (CFReadStreamOpen(stream)) {
		plist = CFPropertyListCreateWithStream(NULL, stream, 0,
		    kCFPropertyListMutableContainers, NULL, NULL);
		CFReadStreamClose(stream);
	}
	CFRelease(stream);
	return (CFMutableDictionaryRef)plist;
}

static bool
save_plist(CFPropertyListRef plist)
{
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL,
	    (const UInt8 *)CACHE, strlen(CACHE), false);
	if (!url) return false;
	CFWriteStreamRef stream = CFWriteStreamCreateWithFile(NULL, url);
	if (!stream) { CFRelease(url); return false; }
	bool ok = false;
	if (CFWriteStreamOpen(stream)) {
		ok = CFPropertyListWrite(plist, stream, kCFPropertyListBinaryFormat_v1_0, 0, NULL) > 0;
		CFWriteStreamClose(stream);
	}
	CFRelease(stream);
	CFRelease(url);
	return ok;
}

static int
app_link(const char *mapping)
{
	char spec[PATH_MAX];
	const char *eq = strchr(mapping, '=');
	if (eq == NULL || eq == mapping) {
		printf("applink: expected /path/in/Applications=/path/to/app\n");
		return 1;
	}
	snprintf(spec, sizeof(spec), "%.*s", (int) (eq - mapping), mapping);
	/* an empty synthetic directory of the volume: this is the one call that accepts no target and
	 * therefore has no same-volume rule; it is what init puts a mount point on */
	if (sysctlbyname("kern.apfs_synthetic", NULL, NULL, (void *) spec, strlen(spec)) != 0 &&
	    errno != EEXIST) {
		printf("applink: synthetic dir %s: %s\n", spec, strerror(errno));
		return 1;
	}
	if (mount("bindfs", spec, MNT_RDONLY, (void *) (eq + 1)) != 0) {
		printf("applink: bindfs %s on %s: %s\n", eq + 1, spec, strerror(errno));
		return 1;
	}
	printf("applink: %s on %s\n", eq + 1, spec);
	return 0;
}

int
main(int argc, char **argv)
{
	if (argc > 2 && strcmp(argv[1], "link") == 0) {
		int rc = app_link(argv[2]);
		if (getenv("APPLINK_KILL") && springboard_pid() > 0) {
			sleep(1);
			kill(springboard_pid(), SIGKILL);
			printf("applink: SpringBoard restarted to show it\n");
		}
		return rc;
	}
	printf("mgisland: waiting for the MobileGestalt cache\n");
	fflush(stdout);
	for (int i = 0; i < WAIT_SECONDS; i++) {
		if (access(CACHE, R_OK) == 0) break;
		sleep(1);
	}
	if (access(CACHE, R_OK) != 0) {
		printf("mgisland: no cache at %s, giving up\n", CACHE);
		return 1;
	}

	CFMutableDictionaryRef plist = load_plist();
	if (!plist) {
		printf("mgisland: cannot parse the cache\n");
		return 1;
	}
	if (argc > 1 && strcmp(argv[1], "dump") == 0) {
		CFWriteStreamRef out = CFWriteStreamCreateWithFile(NULL, NULL);
		(void)out;
		CFDataRef xml = CFPropertyListCreateData(NULL, plist,
		    kCFPropertyListXMLFormat_v1_0, 0, NULL);
		if (xml) {
			fwrite(CFDataGetBytePtr(xml), 1, CFDataGetLength(xml), stdout);
			fflush(stdout);
			CFRelease(xml);
		}
		CFRelease(plist);
		return 0;
	}
	CFMutableDictionaryRef extra = (CFMutableDictionaryRef)
	    CFDictionaryGetValue(plist, CFSTR("CacheExtra"));
	if (!extra || CFGetTypeID(extra) != CFDictionaryGetTypeID()) {
		printf("mgisland: CacheExtra missing\n");
		CFRelease(plist);
		return 1;
	}
	CFMutableDictionaryRef device = (CFMutableDictionaryRef)
	    CFDictionaryGetValue(extra, CFSTR(EXTRA_KEY));
	if (!device || CFGetTypeID(device) != CFDictionaryGetTypeID()) {
		printf("mgisland: %s missing\n", EXTRA_KEY);
		CFRelease(plist);
		return 1;
	}

	CFNumberRef current = (CFNumberRef)CFDictionaryGetValue(device, CFSTR(SUBTYPE_KEY));
	int value = 0;
	bool have = current && CFNumberGetValue(current, kCFNumberIntType, &value);
	printf("mgisland: current ArtworkDeviceSubType = %d\n", have ? value : -1);
	if (have && value == NEW_SUBTYPE) {
		printf("mgisland: already %d, nothing to do\n", NEW_SUBTYPE);
		CFRelease(plist);
		return 0;
	}

	int wanted = NEW_SUBTYPE;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &wanted);
	CFDictionarySetValue(device, CFSTR(SUBTYPE_KEY), number);
	CFRelease(number);

	/* Forge the rest of what an island device reports. These keys are absent
	 * from this port's cache (the iPhone X device tree has no island), so add
	 * them here: product description, the island's vertical location and the
	 * display corner radius, all taken from the iPhone 14 Pro device tree. */
	CFStringRef desc = CFSTR("iPhone 14 Pro");
	CFDictionarySetValue(device, CFSTR("ArtworkDeviceProductDescription"), desc);
	int island = 144;                       /* island-notch-location, LE 0x90 */
	CFNumberRef island_number = CFNumberCreate(NULL, kCFNumberIntType, &island);
	CFDictionarySetValue(device, CFSTR("island-notch-location"), island_number);
	CFRelease(island_number);
	int corner = 55;                        /* display-corner-radius, first half */
	CFNumberRef corner_number = CFNumberCreate(NULL, kCFNumberIntType, &corner);
	CFDictionarySetValue(device, CFSTR("display-corner-radius"), corner_number);
	CFRelease(corner_number);
	printf("mgisland: forged island keys (product=iPhone 14 Pro, island=%d, radius=%d)\n",
	    island, corner);

	if (!save_plist(plist)) {
		printf("mgisland: cannot write the cache\n");
		CFRelease(plist);
		return 1;
	}
	CFRelease(plist);
	printf("mgisland: ArtworkDeviceSubType set to %d\n", NEW_SUBTYPE);
	fflush(stdout);

	/* Only restart SpringBoard when asked: killing it after the system has
	 * started leaves the boot overlay spinning on this port. Run early
	 * instead, so SpringBoard reads the new cache when it starts. */
	if (getenv("MGISLAND_KILL")) {
		sleep(2);
		int pid = springboard_pid();
		if (pid > 0) {
			kill(pid, SIGKILL);
			printf("mgisland: killed SpringBoard (pid %d)\n", pid);
		} else {
			printf("mgisland: SpringBoard not running yet\n");
		}
	}
	return 0;
}
