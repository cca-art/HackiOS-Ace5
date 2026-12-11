/* Stand-ins for helpers that live in the OnePlus 12 tree's other files. */
#include <mach/mach_types.h>
#include <stdint.h>

const uint8_t *
macan_image_file(const char *directory, const char *name, uint64_t *size)
{
	(void)directory; (void)name;
	if (size != 0) {
		*size = 0;
	}
	return 0;
}

void
redwood_lx_keep(const char *text)
{
	(void)text;
}

void
redwood_lx_replay(void)
{
}
