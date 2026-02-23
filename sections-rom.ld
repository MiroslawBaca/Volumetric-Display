#include <zephyr/linker/iterable_sections.h>

/* Keeping the iterable section name aligned with the HTTP service identifier.
 * The Zephyr HTTP server expects: http_resource_desc_<http_service_name>
 */
ITERABLE_SECTION_ROM(http_resource_desc_pov_service, Z_LINK_ITERABLE_SUBALIGN)
