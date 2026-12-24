#include <stdint.h>
#include <stddef.h>

#include <arch/i386/vmm.h>

#include <mm/heap.h>
#include <mm/pmm.h>

#include <lib/kprintf.h>
#include <lib/string.h>
#include <lib/list.h>

// #define DEBUG_HEAP_SLAB
// #define DEBUG_HEAP_PARTIAL
// #define DEBUG_HEAP_EMPTY
// #define DEBUG_HEAP_KMEMCA
// #define DEBUG_HEAP_FREE
// #define DEBUG_HEAP_KMEMCF
// #define DEBUG_HEAP_FFSLAB
// #define DEBUG_HEAP_FPSLAB
// #define DEBUG_HEAP_FREEAD
// #define DEBUG_HEAP_HASHI
// #define DEBUG_HEAP_ALLCLS
// #define DEBUG_HEAP_ALLELS
// #define DEBUG_HEAP_LFREE

#ifdef DEBUG_HEAP_SLAB 
	#define heap_debug_slab(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_slab(...) do { } while (0)
#endif

#ifdef DEBUG_HEAP_PARTIAL 
	#define heap_debug_partial(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_partial(...) do { } while (0)
#endif

#ifdef DEBUG_HEAP_EMPTY
	#define heap_debug_empty(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_empty(...) do { } while (0)
#endif

#ifdef DEBUG_HEAP_KMEMCA
	#define heap_debug_kmemca(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_kmemca(...) do { } while (0)
#endif

#ifdef DEBUG_HEAP_FREE
	#define heap_debug_free(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_free(...) do {} while (0)
#endif 

#ifdef DEBUG_HEAP_KMEMCF
	#define heap_debug_kmemcf(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_kmemcf(...) do {} while (0)
#endif 

#ifdef DEBUG_HEAP_FFSLAB
	#define heap_debug_ffslab(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_ffslab(...) do {} while (0)
#endif 

#ifdef DEBUG_HEAP_FPSLAB
	#define heap_debug_fpslab(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_fpslab(...) do {} while (0)
#endif

#ifdef DEBUG_HEAP_FREEAD
	#define heap_debug_freead(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_freead(...) do {} while (0)
#endif

#ifdef DEBUG_HEAP_HASHI
	#define heap_debug_hashi(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_hashi(...) do {} while (0)
#endif

#ifdef DEBUG_HEAP_ALLCLS
	#define heap_debug_allcls(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_allcls(...) do {} while (0)
#endif

#ifdef DEBUG_HEAP_ALLELS
	#define heap_debug_allels(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_allels(...) do {} while (0)
#endif

#ifdef DEBUG_HEAP_LFREE
	#define heap_debug_lfree(...) kprintf(__VA_ARGS__)
#else
	#define heap_debug_lfree(...) do {} while (0)
#endif


/* 11/15/2026 -- Rewriting this for a SLAB allocator.
 * I don't expect this to be super similar to Linux (obviously), but the current "bump" allocator 
 * is not sufficient.
 *
 * kmalloc acts as a wrapper for a bunch of kmem_caches, which each contain slabs.
 * As a result, existing kmalloc functionality should be maintained. 
 * */

/* Redefinition of kmem_cache for use inside kmem_slab. */
typedef struct kmem_cache_t;

/* Current number of kmem_caches that exist, for small and large caches. */
#define KMEM_CACHES		0x6
#define KMEM_CACHES_L 		0x5

/* Starting location of the Kernel Heap.
 * For now, this space is 0xC1000000 - 0xD0000000.*/
#define KERNEL_HEAP_START 	0xC1000000u
#define MAX_PAGES 		0x16800u
#define PAGE_SIZE 	 	0x1000
#define INIT_LARGE_SLABS 	0x4

/* Page Bitmap we use for allocations. */
static uint8_t page_bitmap[MAX_PAGES];

/* Enum used to track the states of a cache. 
 * This is helpful as it allows us to distinguish between a 
 * newly allocated slab and an used, now empty slab.
 *
 * This is help, as if we want a thread to clean/deallocate a slab,
 * we need to be able to tell the difference. */
typedef enum slab_state_t {
	NEW = 0x0,
	IN_USE = 0x1,
	USED = 0x2
} slab_state;

/* kmem_slabs are placed at the start of an allocated slab. 
 * A free list is used to maintain what to allocate.
 * If all setups occur at kernel boot time, this is very cheap. */
typedef struct kmem_slab_t {
	/* A pointer to the first free memory location. */
	uint32_t* free;

	/* Current state of this slab. */
	slab_state state;

	/* Pointer to the kmem_cache that owns this slab. */
	struct kmem_cache_t* parent_cache;

	/* Pointer to the next and previous slabs.
	 * 11/29/2026 -- This was replaced with a generic list_head struct. */
	list_head slab_node;

	/* For tracking how many allocated and maximum memory chunks are in a slab. */
	uint16_t curr_amnt, max_amnt;

	/* Bitmap for tracking larger allocations.
	 * Originally, Bonwick's paper mentioned a kmem_bufctl object.
	 * This is only used for larger allocations and should be ignored for 
	 * allocations under 256 B */
	uint8_t alloc_bitmap;
} kmem_slab;

/* kmem_cache represents the memory cache which we select free chunks from 
 * based on whatever slab is free.
 * */
typedef struct kmem_cache_t {
	/* Name of the cache. */
	const char* cache_name;

	/* The size of this cache level, meaning an allocated chunk takes up
	 * this much memory */
	uint16_t size;

	/* Pointers to empty, full, and partially used slabs.
	 * 11/29/2026 -- Each of these were replaced with a sentinel list_head node. */
	list_head empty, full, partial;

} kmem_cache;

/* kmem_caches is an array of kmem_cache objects. 
 * */
static kmem_cache kmem_caches[] = {
	{"kmem_cache_8", 8},
	{"kmem_cache_16", 16},
	{"kmem_cache_32", 32},
	{"kmem_cache_64", 64},
	{"kmem_cache_128", 128},
	{"kmem_cache_256", 256},
	{"kmem_cache_512", 512},
	{"kmem_cache_1024", 1024},
	{"kmem_cache_2048", 2048},
	{"kmem_cache_4096", 4096},
	{"kmem_cache_8192", 8192},
};

/* FIXME: For now, these stay, until I fix the allocator. */
uint32_t heap_start 	= 0xC1000000; 
uint32_t heap_curr	= 0xC1000000;
uint32_t heap_end 	= 0xC1000000;

/* My god awful implementation of a hash map (or whatever you want to call it).
 *
 * This is used specifically for freeing large allocations after kfree is called. 
 * In this case, the buffer does not contain the slab itself so we need some way to back track. 
 *
 * Will probably need to decide on a better hash in the future, but something simple should work for now. */
#define HASH_FREE_ENTRIES 0x1F7

typedef struct hash_entry_t {
	kmem_slab* slab;
	struct hash_entry_t* next;
} hash_entry;

hash_entry* free_hashes[HASH_FREE_ENTRIES] = { NULL };

/* Insert an entry into this hash table. 
 *
 * alloc_addr is used as the index into the array. */
static void insert_hash(uint32_t* alloc_addr, kmem_slab* curr_slab) {
	uint32_t entry_addr = (uint32_t) alloc_addr;
	heap_debug_hashi("ADDRESS: %x\n", entry_addr);

	/* Create a new hash_entry object. */
	hash_entry* new_hash = (hash_entry*) fake_kmalloc(sizeof(hash_entry));
	new_hash -> slab = curr_slab;
	new_hash -> next = NULL;

	/* Compute the index of the address. */
	uint32_t index = ((uint32_t) alloc_addr) >> 12;
	index %= HASH_FREE_ENTRIES;
	
	hash_entry **start = &free_hashes[index];
	while(*start) {
		heap_debug_hashi("COLL\n");
		start = &(*start) -> next;
	} 
	*start = new_hash;
}

/* Remove an entry from the hash map. 
 * This occurs after a kfree call, where the slabs entries are
 * no longer needed to track an address. */
static void remove_hash(uint32_t* addr) {
	/* Obtain the hash entry. */
	uint32_t addr_int = (uint32_t) addr;
	uint32_t index = addr_int >> 12; 
	index %= HASH_FREE_ENTRIES;
	hash_entry **match = &free_hashes[index];

	/* Find the entry, remove and free it. */
	while(*match) {
		hash_entry *curr = *match;
		uint32_t compare = (uint32_t) curr -> slab -> free;
		if(compare == addr_int) {
			/* Change this entry and free the memory.*/
			*match = curr -> next;
			fake_free(curr);
			return;
		}
		match = &curr -> next;
	}

}

/* Check to see whether a memory address belong to a slab via hash.
 * If so, return this slab. If not, return NULL.
 * Do not worry about freeing yet. */
static kmem_slab* check_hash(uint32_t free_addr) {
	/* Obatin the hash entry. */
	uint32_t index = free_addr >> 12;
	index %= HASH_FREE_ENTRIES;

	/* Iterate through the hash map, loooking for matches. */
	hash_entry **match = &free_hashes[index];
	while(*match) {
		uint32_t compare_free = (uint32_t) (*match) -> slab -> free;
		if(compare_free == free_addr) {
			kmem_slab* matched_slab = (*match) -> slab;
			return matched_slab;
		}
		match = &(*match) -> next;
	}
	return NULL;
}

/* Bitmap specfic helper functions. */

/* Intialize the page bitmap to all 0's meaning */
static void init_page_bitmap() {
	memset(page_bitmap, 0xFF, MAX_PAGES);
}

/* Print the allocation/free status of a set of 8 pages via bitmap. */
static void print_byte(uint32_t page) {
	uint32_t bitmap_byte 	= page / 0x8000;
	uint8_t info_byte = page_bitmap[bitmap_byte];

	kprintf("BYTE: %b\n", info_byte);
}

/* Set a bit to 0 in the bitmap, indicating it has been allocated. */
static void set_bit_alloc(uint32_t page) {
	/* Divide page by 8 * 4 KB to find which byte to use. 
	 * Divide page by 4 KB, and % 8 which tells us the entry bit. */
	uint32_t bitmap_byte	 = page / 0x8000;
	uint8_t bitmap_bit 	 = (page / 0x1000) % 0x8;

	/* Base on the entry bit, shift 1000 0000 to the right, and OR bitmap. */
	uint8_t bitmap_mask 	 = 0x80u >> bitmap_bit;
	page_bitmap[bitmap_byte] &= ~bitmap_mask;
}

/* Set a bit to 1 in the bitmap, indicating it has been freed. */
static void set_bit_free(uint32_t page) {
	/* Repeat the same process as above, obviously this time setting to 0. */
	uint32_t bitmap_byte	 = page / 0x8000;
	uint8_t bitmap_bit 	 = (page / 0x1000) % 0x8;
	uint8_t bitmap_mask 	 = 0x80u >> bitmap_bit;
	page_bitmap[bitmap_byte] |= bitmap_mask;
}

/* Scans through the bitmap looking for a 1.
 * Returns the corresponding memory address. */
static uint32_t* find_free_page() {
	/* Loop through all the bytes in the bitmap. 
	 * It is important to remember each byte represents 8 * 4 KB = 32 KB,
	 * so logic at the bit level is required to find a specific page. */
	for(size_t curr_byte = 0; curr_byte < MAX_PAGES; curr_byte++) {
		uint8_t count = 0;
		
		/* Iterate throught the bits. */
		for(int8_t curr_bit = 7; curr_bit >= 0; curr_bit--) {
			
			/* Conditional implies free page. */
			if((page_bitmap[curr_byte]>> curr_bit) & 0x1) {
				/* Obtain the memeory address. */
				uint32_t free_address = (curr_byte * 0x8000);
				free_address += (count * 0x1000);
				
				/* Change out bitmap to mark this as allocated. */
				set_bit_alloc(free_address);

				/* Return free address (Pointer makes it more memory-y) */
				return (uint32_t*) free_address;
			}
			count++;
		}
	}
	/* If nothing found, return NULL. */
	return NULL;
}


/* General page allocation and deallocation. */

/* Return a "memory address" to the start of a page.
 * This function is used for allocated full pages. It is the only
 * interface the add_slab function will see. 
 * So, any additional functional that is later added to determine how the PMM and VMM 
 * allocate pages is done at this function and below. 
 *
 * A bitmap is used to determine a page to allocate, starting at the kernel heap address. */
static uint32_t* page_alloc() {
		
	/* Obtain a free virtual page location from bitmap and mark allocated.*/
	uint32_t* base_page_address = find_free_page();
	set_bit_alloc((uint32_t)base_page_address);

	/* Obtain correct virtual address and memory map. */
	uint32_t final_page_address = KERNEL_HEAP_START + (uint32_t) base_page_address;
	map_page(final_page_address, (uint32_t) allocate_page(), P | RW);
	return (uint32_t*)final_page_address;
}	


/* SLAB allocator heavy lifters. */

/* Add a slab to the empty queue for the repsective cache. 
 * We also chop up the entire slab.
 * TODO: BIG SLABS??? I like this entry from the paper I read:
 * "Therefore, for large objects the physical layout is identical to the logical layout.
 * The required slab and bufctl data structures come from their own (small-object!) caches"
 **/
static void add_slab(kmem_cache* cache) {
	/* First, we request some memory and then cast this to a kmem_slab*. */
	uint32_t* slab_address = page_alloc();
	kmem_slab* slab = (kmem_slab*) slab_address;
	slab -> free = NULL;
	slab -> parent_cache = cache;
	slab -> curr_amnt = 0;
	slab -> max_amnt = 0;

	/* Find the first 8 byte aligned address to begin chopping the block up at. */
	uint8_t starting_free_offset = ((sizeof(kmem_slab) + 7) / 8) * 8;
	uint32_t starting_free_addr = starting_free_offset + (uint32_t) slab_address;

	/* Set the first free block in the slab. */
	slab -> free = (uint32_t*) starting_free_addr;
	heap_debug_slab("Start: %x \n", slab -> free);

	/* Compute the final allocatable address for this slab. */
	uint32_t final_addr = (PAGE_SIZE + (uint32_t) slab_address) - (cache -> size << 1);

	/* Essentially, left of <=, we do not want to potentially overwrite the next page in 
	 * virtual memory. To the right, we know the size of a 4KB page (4KB) and where this slab starts,
	 * so don't go past that. We then increment by our required allocation size. */
	uint32_t curr_addr = starting_free_addr;
	for(;curr_addr <= final_addr; curr_addr += cache -> size) {
		/* Cast current address to a pointer. This makes more intuitive sense. 
		 * Then, we can dereference it, and put a memory location there, that is,
		 * a pointer to the next free adress. */
		uint32_t* curr_free = (uint32_t*) curr_addr;
		*curr_free = curr_addr + cache -> size;
		(slab -> max_amnt)++;
	}

	/* Allocate the final block with the value 0xDEADBEEF. */
	*((uint32_t*) curr_addr) = 0xDEADBEEF;
	(slab -> max_amnt)++;

	/* There was some over complex logic for pointers here.
	 * This was replaced by the list interface. However, we still just
	 * add this to the start of the empty queue. */
	list_add(&slab -> slab_node, &cache -> empty);
	slab -> state = NEW;
}		

/* Similar to above, but we add a slab to the larger caches. */
static void add_slab_l(kmem_cache* cache) {
	/* Use our smaller allocator to give use a cache address. */
	kmem_slab* curr_slab = (kmem_slab*) fake_kmalloc(sizeof(kmem_slab));
	curr_slab -> free = NULL;
	curr_slab -> parent_cache = cache;
	curr_slab -> curr_amnt = 0;
	curr_slab -> max_amnt = 0;

	/* Set everything in the allocation bitmap to 1 for free. */
	curr_slab -> alloc_bitmap = 0xFF;

	/* Determine how much memory to request.
	 *
	 * If the size of the cache, and in turn the requested memory, is greater than 
	 * two pages, we need to request an aligned memory address from the PMM (and mapped via the VMM). *
	 * TODO: Add a method that gives us */
	if(cache -> size > PAGE_SIZE) {
		// large_req() ???
	} else {
		/* For larger allocations, we will just treat the free* as a pointer 
		 * to the start of the allocated memory. */
		curr_slab -> free = page_alloc();
	}

	/* Add to the caches empty list. */
	list_add(&curr_slab -> slab_node, &cache -> empty);
	curr_slab -> state = NEW;
}

/* Init all the caches. 
 * This involves requesting and mapping memory, then carving the slabs into each of these pages.
 * Each kmem_cache will intially start with only a single slab. 
 *
 * After this, if request can not be satisfied, additional pages are requested and mapped. */
static void init_kmem_caches() {
	/* Zero the bitmap. */
	init_page_bitmap();
	
	size_t cache_num = 0;
	kmem_cache* curr_cache = NULL;
	/* Interate through all kmem_caches, initializing the first slabs. */
	for(; cache_num < KMEM_CACHES; cache_num++) {
		/* Initialize the first fields of the cache. 
		 * size and cache_name are already intialized.
		 * Use the new list interface. */
		curr_cache = kmem_caches + cache_num;
		init_list_head(&curr_cache -> empty);
		init_list_head(&curr_cache -> full);
		init_list_head(&curr_cache -> partial);
		/* Initialize the first slab, which belongs to this caches empty by default. */
		add_slab(curr_cache);
	}

	/* Initialize the larger memory caches. 
	 * Each slab points to some other buffer, not a free memory location on the slab. 
	 *
	 * FIXME: Remember to change this when testing the larger allocations again....*/
	for(; cache_num < KMEM_CACHES + 4; cache_num++) {
	//for(; cache_num < KMEM_CACHES + KMEM_CACHES_L; cache_num++){
		curr_cache = kmem_caches + cache_num;
		init_list_head(&curr_cache -> empty);
		init_list_head(&curr_cache -> full);
		init_list_head(&curr_cache -> partial);
		
		/* Initially allocated 4 slabs of varying sizes seems "fair".
		 * Decent amount RTG, and do not have to worry about slow allocs right away. */
		for(size_t inc = 0; inc < INIT_LARGE_SLABS; inc++) {
			/* add_slab LARGE. Still adds the slab to the empty queue. */
			add_slab_l(curr_cache);
		}
	} 
}

/* Scan the partial slab, looking for a free address to return. 
 * Also, consider the case where we have to add this slab to the full list. */
static void* scan_partial_slab(kmem_cache* curr_cache) {
	/* Assume we can not find something to begin with. */
	uint32_t* partial_addr = NULL;
	
	/* Check whether the the partial list is empty.
	 * If it is, return NULL. If not, obtain the next free address. */
	if(list_empty(&curr_cache -> partial)) {
		return (void*) NULL;
	}
	kmem_slab* partial_s = list_first_entry(&curr_cache -> partial, struct kmem_slab_t, slab_node);
	partial_addr = partial_s -> free;

	/* In the case this was the last address, 
	 * remove from partial and add this to the full queue. */
	if(*partial_addr == 0xDEADBEEF) {
		/* Remove from partial queue. */
		list_del(&partial_s -> slab_node);

		/* Add to full queue. */
		list_add(&partial_s -> slab_node, &curr_cache -> full);
	}

	/* After that case has been checked, just set this slabs free to the address 
	 * that was contained in the allocated block. */
	partial_s -> free = (uint32_t*) *partial_addr;	
	(partial_s -> curr_amnt)++;

	heap_debug_partial("INSIDE PARTIAL, RETURNED ADDRESS: %x\n", partial_addr);
	heap_debug_partial("NEXT ADDRESS: %x\n", *partial_addr);

	return (void*) partial_addr;
}	

/* Scan the large partial slab.
 * Consider addition to the full list. */
static void* scan_partial_slab_l(kmem_cache* curr_cache) {
	/* If we can not find anything on the partial cache, return. */
	if(list_empty(&curr_cache -> partial)) {
		heap_debug_allcls("EMPTY LARGE PARTIAL\n");
		return (void*) NULL;
	}

	/* Not empty, so obtain the first slab in the partial cache. */
	kmem_slab* partial_s = list_first_entry(&curr_cache -> partial, struct kmem_slab_t, slab_node);
	
	/* We need to obtain the size of this slab, the start of the free memory, and the bitmap. */
	uint32_t partial_addr = (uint32_t)partial_s -> free;
	uint16_t size = curr_cache -> size;
	uint8_t bitmap = partial_s -> alloc_bitmap;

	/* As this is in the partial list, we know at least one buffer must be free
	 * in a slab. So, start at the rightmost bit, with a 1 indicating it is free. */
	uint8_t bitmap_elements = PAGE_SIZE / (size);
	uint32_t* free_addr = NULL;
	uint8_t bm_right = bitmap_elements - 1;
	size_t curr = 0;
        for(; curr < bitmap_elements; curr++) {
		if(bitmap & 0x1) {
			free_addr = (uint32_t*) (partial_addr + (size * bm_right));
			heap_debug_allcls("LARGE PARTIAL, ADDR: %x, ", free_addr);
			break;
		}
		bm_right--;
		bitmap = bitmap >> 1;
	}
	
	/* Update bitmap and check if the bitmap is full.
	 * If so, remove from the partial and add to full queue. */
	uint8_t curr_pos = 0x1 << curr;
	partial_s -> alloc_bitmap &= ~curr_pos;
	heap_debug_allcls("BM MASK: %b, BM UPT: %b \n", curr_pos, partial_s -> alloc_bitmap);

	uint8_t check_bm = partial_s -> alloc_bitmap;
	uint8_t full = 0x0;
	for(size_t i = 0; i < bitmap_elements; i++) {
		if(check_bm & 0x1) {
			full = 0x1;
			break;
		}
		check_bm = check_bm >> 1;
	}
	/* If no free address is found, then we have to move this to the full queue. */
	if(!full) { 
		heap_debug_allcls("FULL! \n");
		list_del(&partial_s -> slab_node);
		list_add(&partial_s -> slab_node, &curr_cache -> full);
	}
		
	/* Return the found address. */
	return (void*) free_addr;
}

/* Take an address from an existing empty slab and move it to the partial queue, or 
 * create a new empty slab (also moving it). */
static void* scan_empty_slab(kmem_cache* curr_cache) {
	/* As far as I know right now, for small allocations, we should not have
	 * to worry about any weird issues in selecting a memory address from a empty slab.
	 * Things may get interesting after massive slabs... */

	/* If no empties exist, create one. */
	if(list_empty(&curr_cache -> empty)) {	
		kprintf("ALLOC EMPTY \n");
		add_slab(curr_cache);
	}
	kmem_slab* curr_slab = list_first_entry(&curr_cache -> empty, struct kmem_slab_t, slab_node);
	uint32_t* empty_addr = curr_slab -> free;
	
	/* Remove this slab from empty, and add it to the partial queue. */
	list_del(&curr_slab -> slab_node);
	list_add(&curr_slab -> slab_node, &curr_cache -> partial);
	
	/* Also set the slabs new free to the next free. */
	curr_slab -> free = (uint32_t*) *empty_addr;
	(curr_slab -> curr_amnt)++;

	heap_debug_empty("INSIDE EMPTY, RETURNED ADDRESS: %x\n", empty_addr);
	heap_debug_empty("NEXT ADDRESS: %x\n", *empty_addr);
	
	/* Set the state of this slab and return mem addr. */
	curr_slab -> state = IN_USE;
	return (void*) empty_addr;
}

/* Scan or create an empty slab, if none exist.
 * Consider addition to the full list */
static void* scan_empty_slab_l(kmem_cache* curr_cache) {
	/* If nothing is in empty queue, request an empty slab. */
	if(list_empty(&curr_cache -> empty)) {
		heap_debug_allels("ADDING SLAB TO LARGE EMPTY\n");
		add_slab_l(curr_cache);
	}
	kmem_slab* empty_s = list_first_entry(&curr_cache -> empty, struct kmem_slab_t, slab_node);

	/* The free address is always going to be the *free in the slab.
	 * However, we must still indicate this in the BM, which is involved.
	 * For these allocations, add to partial.
	 * For allocations >= PAGE_SIZE, we do not care (straight to full). */
	uint32_t cache_size = curr_cache -> size;

	if(cache_size < PAGE_SIZE) {
		uint8_t bitmap_elements = PAGE_SIZE / (cache_size);

		/* Set *free to allocated. */
		uint8_t bm_pos = 1 << (bitmap_elements - 1);
		
		empty_s -> alloc_bitmap &= ~bm_pos;
		heap_debug_allels("BM ELES: %d, BM MASK: %b, NBM: %b, ", bitmap_elements, bm_pos, empty_s -> alloc_bitmap);
		list_del(&empty_s -> slab_node);
		list_add(&empty_s -> slab_node, &curr_cache -> partial);
	} else {
		list_del(&empty_s -> slab_node);
		list_add(&empty_s -> slab_node, &curr_cache -> full);
	}
	/* Use to add this to the hash mapping when initialized, now add when allocated instead. */
	insert_hash(empty_s -> free, empty_s);

	/* Set the slabs state and return the address. */
	empty_s -> state = IN_USE;
	uint32_t* free_addr = empty_s -> free;
	heap_debug_allels("ADDR: %x\n", free_addr);
	return (void*) free_addr;
}


/* Return the first memory segment from the current kmem_cache. */
static void* kmem_cache_alloc(kmem_cache* curr_cache) {
	/* If the current cache has a partial queue, prefer that.
	 * CPU caches may treat us a little better. */
	uint32_t* free_addr = NULL;

	/* Size of the cache determines whether to call the large or small allocator.
	 * FIXME: I really do not like this hard coded value...*/
	heap_debug_kmemca("Inside size: %d\n", curr_cache -> size);
	if(curr_cache -> size <= 256) {
		if(free_addr = (uint32_t*) scan_partial_slab(curr_cache)) {
			heap_debug_kmemca("USE PARTIAL ADDR: %x\n", free_addr); 
			return (void*) free_addr;
		}
	
		/* If we can not get a partial address, we have to take from a new slab.
		* I say take and not create, as it may be the case that a new slab already exist,
	 	* but nothing has been allocated from it just yet. */
		if(free_addr = (uint32_t*) scan_empty_slab(curr_cache)) {
			heap_debug_kmemca("USE EMPTY ADDR: %x\n", free_addr);
			return (void*) free_addr;
		}
	} else {
		/* Repeat the same process, calling the larger scanners. */
		if(free_addr = (uint32_t*) scan_partial_slab_l(curr_cache)) {
			heap_debug_kmemca("USE PARTIAL LARGE ADDR: %x\n", free_addr); 
			return (void*) free_addr;
		}
	
		/* If we can not get a partial address, we have to take from a new slab.
		* I say take and not create, as it may be the case that a new slab already exist,
	 	* but nothing has been allocated from it just yet. */
		if(free_addr = (uint32_t*) scan_empty_slab_l(curr_cache)) {
			heap_debug_kmemca("USE EMPTY LARGE ADDR: %x\n", free_addr);
			return (void*) free_addr;
		}
	}

	/* Nothing found, force the calling func to deal with it. */
	return (void*) NULL;
}

/* Free a memory address, but do not touch the slab's state. */
static void free_slab(kmem_slab* curr_slab, void* free_addr) {
	/* Obtain the memory address at the start of the free list. */
	uint32_t* first_free = curr_slab -> free;	
	heap_debug_freead("FREEING ADDRESS: %x\n", (uint32_t*) free_addr);

	/* Cast free address into a uint32_t*, storing this newly caculated address. */
	uint32_t* free_addr_nvoid = (uint32_t*) free_addr;
	*free_addr_nvoid = (uint32_t) first_free;
	
	/* Set the first free address to the newly freed address in slab. */
	curr_slab -> free = free_addr;
	(curr_slab -> curr_amnt)--; 
}

/* Free a memory address and add this slab to the caches partial queue. */
static void free_full_slab(kmem_cache* curr_cache, kmem_slab* curr_slab, void* free_addr) {
	/* Remove from the slab from the current full, and to partial. */
	list_del(&curr_slab -> slab_node);
	list_add(&curr_slab -> slab_node, &curr_cache -> partial);

	/* Free this memory in the slab. */
	free_slab(curr_slab, free_addr);
}

static void free_partial_slab(kmem_cache* curr_cache, kmem_slab* curr_slab, void* free_addr) {
	/* Remove from partial and add to empty. */
	list_del(&curr_slab -> slab_node);
	list_add(&curr_slab -> slab_node, &curr_cache -> empty);

	/* Free this memory in the slab. */
	free_slab(curr_slab, free_addr);
	
	/* Set this slab to USED. */
	curr_slab -> state = USED;
}

/* Free a memory address from a large slab. */
static void kmem_cache_free_l(kmem_slab* curr_slab, void* free_addr) {
	/* Remove this buffer index from the bitmap.
	 * Then, pass through the bitmap again, to see if everything has been
	 * freed. If so, we know we can remove this from our hash map.
	 * It also may be the case we have to add this to a partial list if full,
	 * or empty list if we are freeing the final address. */
	kmem_cache* curr_cache = curr_slab -> parent_cache;
	uint16_t cache_size = curr_cache -> size;
	uint8_t num_of_entries = PAGE_SIZE / cache_size;
	uint8_t curr_bm = curr_slab -> alloc_bitmap;

	/* Calculate the entry to update in the bitmap. */
	uint32_t shifted_loc = ((uint32_t) free_addr) % PAGE_SIZE;
	uint8_t upd_bm_pos = (shifted_loc / cache_size) + 1;
	uint8_t upd_bitmask = 0x01 << num_of_entries;
	heap_debug_lfree("FREEING: %x, BM BEF: %b, ", (uint32_t*)free_addr, curr_bm);
	
	/* Determine whether the current slab was on the full list. 
	 * Assume it is to start. */
	uint8_t is_full = 0x1;
	uint8_t shift_amnts = num_of_entries;
	while(shift_amnts) {
		/* Continuously check rightmost bit for 1. */
		if(curr_bm & 0x1) {
			is_full = 0x0;
			break;
		}
		curr_bm >>= 1;
		shift_amnts--;
	}

	/* Create the bitmask to update the current bitmask. */
	while(upd_bm_pos) {
		upd_bitmask >>= 1; 
		upd_bm_pos--;
	}
	/* Apply the bitmask and get it back to perform checks. */
	curr_slab -> alloc_bitmap |= upd_bitmask;	
	curr_bm = curr_slab -> alloc_bitmap;
	heap_debug_lfree("BM AFTER: %b, ", curr_bm);

	/* Now we need to check to see if the bitmask is empty. */
	uint8_t is_empty = 0x1;
	shift_amnts = num_of_entries;
	while(shift_amnts) {
		/* If we read a 0, there is still an allocations. */
		if(!(curr_bm & 0x1)) {
			is_empty = 0x0;
			break;
		}
		curr_bm >>= 1;
		shift_amnts--;
	}

	/* If we are a large block, we know we were on the full queue, as there is only
	 * one allocation to take place. So remove and add to the empty queue. */
	if(cache_size >= PAGE_SIZE) {
		/* Also, remove the hash mapping. */
		remove_hash((uint32_t*)free_addr);
		list_del(&curr_slab -> slab_node);
		list_add(&curr_slab -> slab_node, &curr_cache -> empty);
		heap_debug_lfree("LARGE CASE\n");
		return;
	}

	/* In the case we were full, we move from full -> partial. 
	 * Do not modify hash in this case, as some addresses are still allocated. */
	if(is_full) {
		list_del(&curr_slab -> slab_node);
		list_add(&curr_slab -> slab_node, &curr_cache -> partial);
		heap_debug_lfree("F to P\n");
		return;
	}

	/* If we are now empty, partial -> empty, and remove hash.
	 * Also, change the slabs state to USED. */
	if(is_empty) {
		remove_hash((uint32_t*)free_addr);
		list_del(&curr_slab -> slab_node);
		list_add(&curr_slab -> slab_node, &curr_cache -> empty);
		curr_slab -> state = USED;
		heap_debug_lfree("P to E\n");
		return;
	}

	heap_debug_lfree("P to P\n");
}

/* Free a memory address from a "small" slab (512 bytes MAX). 
 * This will not be used for larger allocations where an additional slab 
 * is used to point at the buffer. */
static void kmem_cache_free(kmem_cache* curr_cache, void* free_addr) {
	/* Check if the cache is full. If it is, we need to remove it from the 
	 * full cache and add it to the partial cache. */
	uint32_t f_slab = ((uint32_t)free_addr) & ~(0xFFF);	
	kmem_slab* curr_slab = (kmem_slab*) f_slab;
	volatile uint16_t curr_alloc = curr_slab -> curr_amnt;
	volatile uint16_t max_alloc = curr_slab -> max_amnt;

	heap_debug_free("CURR_ALLOC: %d, MAX_ALLOC %d\n", curr_alloc, max_alloc);
	/* If condition is true, the slab is obviously full */
	if(curr_alloc == max_alloc) {
		heap_debug_free("SLAB IS FULL\n");
		free_full_slab(curr_cache, curr_slab, free_addr);
		return;
	}
	
	/* If we only have one slab, then we become empty. 
	 * Else just free this address normally. */
	if(curr_alloc == 1) {
		free_partial_slab(curr_cache, curr_slab, free_addr);
	} else {
		free_slab(curr_slab, free_addr);
	}
	heap_debug_free("SLAB IS PARTIAL\n");
	/* Rely on callers to set additional meta data, i.e. curr_amnt and slab_state */
}


void* kmalloc(size_t size) {
	if(size == 0) {
		return NULL;
	}
	uint8_t* return_heap = (uint8_t*)heap_curr;
	heap_curr += size;

	if(heap_curr >= heap_end) {
		map_page(heap_end, (uint32_t)allocate_page(), P | RW);
		heap_end += 0x1000;
	}

//	kprintf("SIZE ALLOC: %x, CURR HEAP: %x\n", size, return_heap);

	return return_heap;
}


/* Fake function we are using for now... this will eventually replace kmalloc.
 * TODO: Add flags to apply to page tables*/
void* fake_kmalloc(size_t size) {
	/* If size == 0, they asked for no memory, so return NULL. */
	if(size == 0) {
		return NULL;
	}
	
	size_t cache_num = 0;
	/* Find the cache with the smallest chunk that fits this request. */
	for(; cache_num < KMEM_CACHES + KMEM_CACHES_L; cache_num++) {
		kmem_cache* curr_cache = kmem_caches + cache_num;
		if(curr_cache -> size >= size) {
			return kmem_cache_alloc(curr_cache);
		}
	}

	return (void*) NULL;
}

/* Fake free function, eventually replacig the real free(). */
void fake_free(void* free_addr) {
	/* Obtain the starting slab address. */
	uint32_t free_slab = ((uint32_t)free_addr) & ~(0xFFF);	

	/* If free_slab address hits on a large hash mapping, free it the large way.
	 * If not, free it small. */
	kmem_slab* hit = NULL;
	if((hit = check_hash(free_slab))) {
		kmem_cache_free_l(hit, free_addr);
		return;
	}
	heap_debug_free("FREEING ADDRESS: %x AT SLAB: %x\n", (uint32_t*)free_addr, free_slab);
	
	/* Do the work to free this address. */
	kmem_cache* parent_cache = ((kmem_slab*) free_slab) -> parent_cache;
	/* TODO: Fix the parameter list on this to slab, free (no parent) */
	kmem_cache_free(parent_cache, free_addr);
}

void free(uint32_t* loc) {	
	// Doing nothing rn lol
	//
	*loc = 0x0;
}



void init_heap() {
	map_page(heap_start, (uint32_t)allocate_page(), P | RW);
	heap_end += 0x1000;

	init_kmem_caches();
	uint32_t* ptr2 = (uint32_t*) fake_kmalloc(2048);
	uint32_t* ptr3 = (uint32_t*) fake_kmalloc(2048);
	uint32_t* ptr4 = (uint32_t*) fake_kmalloc(2048);
	uint32_t* ptr5 = (uint32_t*) fake_kmalloc(2048);
	fake_free(ptr2);
	fake_free(ptr3);
	fake_free(ptr4);
	fake_free(ptr5);
	ptr2 = (uint32_t*) fake_kmalloc(2048);
	ptr3 = (uint32_t*) fake_kmalloc(2048);
	ptr4 = (uint32_t*) fake_kmalloc(2048);
	fake_free(ptr2);
	fake_free(ptr3);
	fake_free(ptr4);
}

	
