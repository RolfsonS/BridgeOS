#include <stdint.h>
#include <stddef.h>

#include <lib/string.h>
#include <lib/kprintf.h>

#include <mm/heap.h>

#include <net/arp.h>
#include <net/byteorder.h>
#include <net/eth.h>
#include <net/ip4.h>
#include <net/net.h>

#include <drivers/terminal.h>

#define HT_ETH 		0x1
#define PT_IP4		0x800
#define HL_ETH 		0x6
#define PL_IP4		0x4
#define ARP_REQ		0x1
#define ARP_REP		0x2

#define ARP_CACHE_SIZE 	10

/* ARP is also an "endpoint" protocol, so this is turned ON by default. */
#define PRINT_ARP_INFO

#ifdef PRINT_ARP_INFO
	#define arp_print(...) kprintf(__VA_ARGS__)
#else
	#define arp_print(...) kprintf(__VA_ARGS__)
#endif
 
/* Statically initialized ARP cache for now.
 * I want to look into creating a vector for this stuff, need to implement that and mem allocator.
 *
 * --- I was wrong, it turns out this should be a fixed size to prevent spoof attacks.
 * */
arp_cache_entry arp_cache[ARP_CACHE_SIZE];

static void print_mac(uint8_t* mac) {
	/* New lining left to the calling function */
	arp_print("%X:%X:%X:%X:%X:%X",
			mac[0], mac[1], mac[2], 
			mac[3], mac[4], mac[5]);		
}

static void print_ip(uint8_t* ip) {
	/* New lining left to the calling function */
	arp_print("%d.%d.%d.%d",
			ip[0], ip[1], ip[2], ip[3]);
}

/* Print all information for ARP packets. */
static void print_arp_info(arp_packet* packet) {
	/* Print all relevant fields. Convert Byte Ordering.(See net/arp.h)*/
	uint16_t ht = ntohs(packet -> htype);
	uint16_t pt = ntohs(packet -> ptype);
	arp_print("HTYPE: %x, PTYPE: %x\n", ht, pt);

	uint8_t hl = packet -> hlen;
	uint8_t pl = packet -> plen;
	arp_print("HLEN: %x, PLEN: %x\n", hl, pl);

	uint16_t op = ntohs(packet -> oper);
	arp_print("OPER: %x\n", op);

	/* Sender MAC address. */
	arp_print("Sender MAC: ");
	print_mac(packet -> sha);

	/* Sender IPv4 (for now) address. */
	arp_print("\nSender IP: ");
	print_ip(packet -> spa);

	/* Target MAC address. */
	arp_print("\nTarget MAC: ");
	print_mac(packet -> tha);

	/* Target IPv4. */
	arp_print("\nTarget IP: ");
	print_ip(packet -> tpa);
	
	arp_print("\n");
}

static void print_arp_rx(pkt_buff* pkt) {
	/* Cast the pkt_buff data to an arp packet.
	 * Then, if this is a request vs response, the information that we 
	 * are going to print to the screen is going to be different in either case. */
	arp_packet* arp_pkt = (arp_packet*) pkt -> data;
	terminal_setcolor(VGA_COLOR_LIGHT_RED);
	
	if(ntohs(arp_pkt -> oper) & ARP_REQ) { 
		arp_print("ARP REQ from IP: ");
		print_ip(arp_pkt -> spa);
		arp_print(" MAC: ");
		print_mac(arp_pkt -> sha);
		arp_print(" Looking for IP: ");
		print_ip(arp_pkt -> tpa);
	} else {
		arp_print("ARP REP from IP: ");
		print_ip(arp_pkt -> spa);
		arp_print(" MAC: ");
		print_mac(arp_pkt -> sha);
	}
	arp_print("\n");
	terminal_setcolor(VGA_COLOR_WHITE);
}

static void print_arp_tx(pkt_buff* pkt) {
	/* Cast, then check whether we are requesting or responding. */
	arp_packet* arp_pkt = (arp_packet*) pkt -> data;
	terminal_setcolor(VGA_COLOR_LIGHT_RED);

	if(ntohs(arp_pkt -> oper) & ARP_REP) { 
		arp_print("ARP REP to IP: ");
		print_ip(arp_pkt -> tpa);
		arp_print(" MAC: ");
		print_mac(arp_pkt -> tha);
		arp_print(" from IP: ");
		print_ip(arp_pkt -> spa);
		arp_print(" MAC: ");
		print_mac(arp_pkt -> sha);
	} else {
		/* TODO: Once we have to ARP for MAC address, figure this out. */
	}
	arp_print("\n");
	terminal_setcolor(VGA_COLOR_WHITE);
}

static void print_arp_cache() {
	arp_cache_entry* cache = arp_cache;
	while(cache -> state) {
		/* Iterate through all good entries */
		kprintf("IP: ");
		print_ip(cache -> ip);
		kprintf("\n");

		kprintf("MAC: ");
		print_mac(cache -> mac);
		kprintf("\n");

		cache++;
	}

}

/* Update, or not, the contents of the ARP cache. */
static void arp_update_cache(arp_packet* packet) {
	arp_cache_entry* cache = arp_cache; 

	/* If this hits, we have a good entry.
	 * So just check IP and MAC match do ensure its not a dup */
	while(cache -> state) {
		int8_t ip_comp = memcmp(packet -> spa, cache -> ip, 4);  
		int8_t mac_comp = memcmp(packet -> sha, cache -> mac, 6);

		/* If they are both the same, memcmp returns 0 */
		if(ip_comp == 0 && mac_comp == 0) {
			return;
		}
		cache++;
	}

	/* Empty entry, or out of room. This needs to change */
	/* For now, just copy everything, and set to GOOD */
	memcpy(cache -> ip, packet -> spa, 4);
	memcpy(cache -> mac, packet -> sha, 6);
	cache -> state = GOOD;
}

/* TODO: Send a ARP request Packet */
static void arp_req() {
	
}

/* Send an ARP response packet */
static void arp_resp(pkt_buff* pkt) {
	/* Create a new ARP packet, fill in the fields.
	 * Requires us to obtain our IP and MAC addresses.
	 *
	 * Update 2026-10-24: No more kmalloc, reuse pkt_buff.*/
	arp_packet* arp = (arp_packet*) pkt -> data;	
	
	/* Set hardware type, protocol type, hardware length, protocol length, op.
	 * Remember, convert to network endianess */
	arp -> htype = htons(HT_ETH);
	arp -> ptype = htons(PT_IP4);
	arp -> hlen = HL_ETH;
	arp -> plen = PL_IP4;
	arp -> oper = htons(ARP_REP);

	/* Sender Hardware and IP Addresses are ours.
	 * --- Change get vs ret address calls. */
	memcpy(arp -> sha, get_mac(), sizeof(pkt -> MAC));
	memcpy(arp -> spa, ret_ip(), sizeof(pkt -> IP));
	
	/* Target Hardware and IP addresses belong to requesting arp packet */
	memcpy(arp -> tha, pkt -> MAC, sizeof(pkt -> MAC));
	memcpy(arp -> tpa, pkt -> IP, sizeof(pkt -> IP));

	/* Using pkt_buff*, add the network layer(2.5) type. 
	 * As this is a response, also initialize the size. */
	pkt -> n_type = NET_ARP;
	pkt -> size = sizeof(arp_packet);
	print_arp_tx(pkt);

	/* Pass this down to ethernet layer.
	 * Eth layer needs to know destination MAC and size. */
 	eth_send(pkt);	
}

/* Init first entry of ARP cache */
void init_arp_cache() {
	arp_cache -> state = EMPTY;
}

void arp_recv(pkt_buff* pkt) {
	/* Cast to ARP packet. Then, depending on the Operation field, we 
	 * know to either update ARP cache or create a response. */
	arp_packet* arp = (arp_packet*) pkt -> data;
	print_arp_rx(pkt);

	/* Regardless of whether this is meant for us or not, we still update ARP cache. */
	/* We can also update this packets senders IP */
	arp_update_cache(arp);
	memcpy(pkt -> IP, arp -> spa, sizeof(pkt -> IP));

	/* Then, verify IP address matches our IP.x
	 * IPv4 address is statically defined in ip4.c */
	uint8_t* ip = ret_ip();
	if(!memcmp(ip, pkt -> IP, sizeof(pkt -> IP))) {
		return;
	}

	/* Check to see if we have to repsond. */
	if(ntohs(arp -> oper) & ARP_REQ) {
		/* Handle the ARP request. */
		arp_resp(pkt);
	} 
}

/* Search the ARP cache for a MAC address (assume we have it for now) */
uint8_t* search_arp_cache(void* ip) {
	arp_cache_entry* cache_entry = arp_cache;

	/* TODO: Fix all other loops, ARP cache is fixed size */
	for(size_t entry = 0; entry < ARP_CACHE_SIZE; entry++) {
		if(!memcmp(cache_entry -> ip, ip, sizeof(cache_entry -> ip))) {
			return cache_entry -> mac;
		}
		cache_entry++;
	}

} 


















