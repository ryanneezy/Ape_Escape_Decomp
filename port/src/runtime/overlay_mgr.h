/* overlay_mgr.h: overlay manager — tracks which overlay is resident and
 * switches the dispatch sub-table accordingly. */
#ifndef OVERLAY_MGR_H
#define OVERLAY_MGR_H

#include "native/psx_mem.h"

#ifdef __cplusplus
extern "C" {
#endif

void overlay_mgr_init(void);

/* Switch the active overlay by directory name (e.g. "boot", "memory_card"). */
void overlay_mgr_set_by_name(const char *name);

/* Called when an overlay is loaded into RAM. File-ID-based identification
 * is deferred to T16; for now this is a no-op placeholder. */
void overlay_mgr_on_load(int file_id, psx_addr_t dest);

#ifdef __cplusplus
}
#endif

#endif /* OVERLAY_MGR_H */
