#pragma once

#include_next <libnbd.h>

#ifndef LIBNBD_HAVE_NBD_BLOCK_STATUS_64
#include <errno.h>
#include <stdlib.h>

// OL8 libnbd returns pairs of 32-bit lengths and flags. The Go binding
// expects one 64-bit extent per pair, with the same byte offset.
typedef struct {
    uint64_t length, flags;
} nbd_extent;

typedef struct {
    int (*callback)(void *, const char *, uint64_t, nbd_extent *, size_t, int *);
    void *user_data;
    void (*free)(void *);
} nbd_extent64_callback;

static int convert_extents(void *data, const char *context, uint64_t offset,
                           uint32_t *entries, size_t count, int *error)
{
    nbd_extent64_callback *cb = data;
    nbd_extent *extents = calloc(count / 2, sizeof *extents);
    if (!extents && count) {
        *error = ENOMEM;
        return -1;
    }
    for (size_t i = 0; i < count / 2; i++) {
        extents[i].length = entries[2 * i];
        extents[i].flags = entries[2 * i + 1];
    }
    int ret = cb->callback(cb->user_data, context, offset, extents, count / 2, error);
    free(extents);
    return ret;
}

#define LIBNBD_HAVE_NBD_BLOCK_STATUS_64 1
static inline int nbd_block_status_64(struct nbd_handle *h, uint64_t count,
                                      uint64_t offset, nbd_extent64_callback cb,
                                      uint32_t flags)
{
    // mapExtents resumes at the end of the returned range.
    const uint64_t limit = 1ULL << 31;
    nbd_extent_callback legacy = { .callback = convert_extents, .user_data = &cb };
    int ret = nbd_block_status(h, count < limit ? count : limit, offset, legacy, flags);
    if (cb.free)
        cb.free(cb.user_data);
    return ret;
}
#endif
