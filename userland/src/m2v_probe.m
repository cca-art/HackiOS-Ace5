/*
 * m2v_probe: where Metal's device discovery fails on this port.
 */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <IOKit/IOKitLib.h>
#include <objc/runtime.h>
#include <stdio.h>

static void
show(io_service_t svc, const char *key)
{
	CFTypeRef v = IORegistryEntryCreateCFProperty(svc, (__bridge CFStringRef)[NSString stringWithUTF8String:key],
	    kCFAllocatorDefault, 0);

	if (v == NULL) {
		printf("probe: %s = (none)\n", key);
		return;
	}
	printf("probe: %s = %s\n", key, [[(__bridge id)v description] UTF8String]);
	CFRelease(v);
}

int
main(void)
{
	@autoreleasepool {
		io_service_t svc;

		printf("probe: ---- accelerator service ----\n");
		svc = IOServiceGetMatchingService(0, IOServiceMatching("IOAcceleratorES"));
		printf("probe: IOAcceleratorES = %#x\n", svc);
		if (svc == IO_OBJECT_NULL) {
			svc = IOServiceGetMatchingService(0, IOServiceMatching("IOAccelerator"));
			printf("probe: IOAccelerator   = %#x\n", svc);
		}
		if (svc != IO_OBJECT_NULL) {
			show(svc, "MetalPluginName");
			show(svc, "MetalPluginClassName");
			IOObjectRelease(svc);
		}

		printf("probe: ---- the bundle Metal would open ----\n");
		{
			NSBundle *b = [NSBundle bundleWithPath:@"/System/Library/Extensions/RedwoodMetal.bundle"];
			Class c, p;

			printf("probe: bundle = %p\n", b);
			if (b != nil) {
				printf("probe: executable = %s\n", [[b executablePath] UTF8String]);
				c = [b classNamed:@"RedwoodMetalDevice"];
				printf("probe: classNamed = %s\n", c != Nil ? class_getName(c) : "nil");
				p = [b principalClass];
				printf("probe: principalClass = %s\n", p != Nil ? class_getName(p) : "nil");
			}
		}

		printf("probe: ---- what Metal itself makes of it ----\n");
		{
			id d = MTLCreateSystemDefaultDevice();

			printf("probe: MTLCreateSystemDefaultDevice = %s\n",
			    d != nil ? class_getName(object_getClass(d)) : "nil");
			if (d != nil) {
				printf("probe: name = %s\n", [[(id<MTLDevice>)d name] UTF8String]);
			}
		}
		printf("probe: done\n");
	}
	return 0;
}
