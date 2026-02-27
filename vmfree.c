#include "vm.h"
#include "vmlib.h"

/**
 * The vmfree() function frees the memory space pointed to by ptr,
 * which must have been returned by a previous call to vmmalloc().
 * Otherwise, or if free(ptr) has already been called before,
 * undefined behavior occurs.
 * If ptr is NULL, no operation is performed.
 */
void vmfree(void *ptr)
{
    if (ptr == NULL) return;

    // header is 8 bytes before payload
    struct block_header *hdr =
        (struct block_header *)((char *)ptr - sizeof(struct block_header));

    // if already free, do nothing
    if (!(hdr->size_status & VM_BUSY)) return;

    // mark this block free (keep its prevbusy bit)
    uint64_t prevbusy_bit = hdr->size_status & VM_PREVBUSY;
    size_t size = BLKSZ(hdr);
    hdr->size_status = (uint64_t)size | prevbusy_bit; // VM_BUSY cleared

    // write footer for this free block
    struct block_footer *ftr =
        (struct block_footer *)((char *)hdr + size - sizeof(struct block_footer));
    ftr->size = (uint64_t)size;

    // ---- coalesce with next if next is free ----
    struct block_header *next =
        (struct block_header *)((char *)hdr + size);

    if (next->size_status != VM_ENDMARK && !(next->size_status & VM_BUSY)) {
        size_t next_size = BLKSZ(next);
        size += next_size;

        // update hdr to merged size (still free, same prevbusy bit)
        hdr->size_status = (uint64_t)size | prevbusy_bit;

        // update footer to end of merged block
        ftr = (struct block_footer *)((char *)hdr + size - sizeof(struct block_footer));
        ftr->size = (uint64_t)size;
    }

    // ---- coalesce with prev if prev is free ----
    if (!(hdr->size_status & VM_PREVBUSY)) {
        // previous block footer is just before this header
        struct block_footer *prev_ftr =
            (struct block_footer *)((char *)hdr - sizeof(struct block_footer));
        size_t prev_size = (size_t)prev_ftr->size;

        struct block_header *prev_hdr =
            (struct block_header *)((char *)hdr - prev_size);

        // prev should be free by the prevbusy bit, but double-check
        if (!(prev_hdr->size_status & VM_BUSY)) {
            uint64_t prev_prevbusy_bit = prev_hdr->size_status & VM_PREVBUSY;

            size_t merged = prev_size + BLKSZ(hdr);

            prev_hdr->size_status = (uint64_t)merged | prev_prevbusy_bit;

            struct block_footer *merged_ftr =
                (struct block_footer *)((char *)prev_hdr + merged - sizeof(struct block_footer));
            merged_ftr->size = (uint64_t)merged;

            hdr = prev_hdr;
            size = merged;
            prevbusy_bit = prev_prevbusy_bit;
        }
    }

    // ---- fix PREVBUSY bit of the block after the (possibly merged) free block ----
    struct block_header *after =
        (struct block_header *)((char *)hdr + size);

    if (after->size_status != VM_ENDMARK) {
        // previous is free now
        after->size_status &= ~((uint64_t)VM_PREVBUSY);
    }
}
