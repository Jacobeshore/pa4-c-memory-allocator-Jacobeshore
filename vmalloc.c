#include "vm.h"
#include "vmlib.h"

void *vmalloc(size_t size)
{
	if (size == 0) return NULL;

    // 1) Compute needed block size = header + payload, round up to 16, min 16
    size_t needed = size + sizeof(struct block_header);
    needed = (needed + 15) & ~((size_t)15);   // round up to multiple of 16
    if (needed < 16) needed = 16;

    // 2) Best-fit search over entire heap
    struct block_header *best = NULL;
    size_t best_size = 0;

    for (struct block_header *cur = heapstart;
         cur->size_status != VM_ENDMARK;
         cur = (struct block_header *)((char *)cur + BLKSZ(cur)))
    {
        size_t cur_size = BLKSZ(cur);
        int cur_busy = cur->size_status & VM_BUSY;

        if (!cur_busy && cur_size >= needed) {
            if (best == NULL || cur_size < best_size) {
                best = cur;
                best_size = cur_size;
                if (best_size == needed) {
                    // perfect fit; still OK to stop early, but policy says
                    // "traverse entire heap". We'll keep scanning to be safe.
                }
            }
        }
    }

    if (best == NULL) return NULL;

    // Preserve prevbusy bit from the chosen free block
    uint64_t prevbusy_bit = best->size_status & VM_PREVBUSY;

    size_t remain = best_size - needed;

    // 3) Allocate: split if remainder can form a valid block (>= 16)
    if (remain >= 16) {
        // --- allocated block at 'best'
        best->size_status = (uint64_t)needed | prevbusy_bit | VM_BUSY;

        // --- new free block right after it
        struct block_header *freehdr =
            (struct block_header *)((char *)best + needed);

        freehdr->size_status = (uint64_t)remain | VM_PREVBUSY; // prev is busy now

        // footer for the new free block
        struct block_footer *ftr =
            (struct block_footer *)((char *)freehdr + remain - sizeof(struct block_footer));
        ftr->size = (uint64_t)remain;

        // next block after the new free block: prev is FREE, so clear PREVBUSY
        struct block_header *next =
            (struct block_header *)((char *)freehdr + remain);
        if (next->size_status != VM_ENDMARK) {
            next->size_status &= ~((uint64_t)VM_PREVBUSY);
        }
    } else {
        // --- no split: allocate entire best block
        best->size_status = (uint64_t)best_size | prevbusy_bit | VM_BUSY;

        // next block: prev is BUSY, so set PREVBUSY
        struct block_header *next =
            (struct block_header *)((char *)best + best_size);
        if (next->size_status != VM_ENDMARK) {
            next->size_status |= VM_PREVBUSY;
        }
    }

    // 4) Return payload pointer (16-byte aligned)
    return (void *)((char *)best + sizeof(struct block_header));
}
