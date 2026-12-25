#include <stdint.h>
#include <stddef.h>

#include <lib/kprintf.h>
#include <lib/string.h>

#include <mm/heap.h>

#include <net/net.h>
#include <net/byteorder.h>
#include <net/eth.h>
#include <net/arp.h>
#include <net/ip4.h>

#include <drivers/terminal.h>

/* Similar to IP4, general printing for ethernet is turned OFF by default. */
#define PRINT_ETH_INFO

#ifdef PRINT_ETH_INFO
	#define eth_print(...) kprintf(__VA_ARGS__)
#else
	#define eth_print(...) do { } while (0)
#endif

/* Ethernet device.
 *
 * TODO: Fix this, add a clean way to add network devices. */
net_dev_t* eth_dev; 

/* Mask  lower 16 bits of Ethertype to find the correct handler, 
 * so max 16 entires */
#define ETHER_TYPES	0xF
#define ETHER_MASK 	0xF

/* Interface for Ethertype Handler */
typedef struct eth_type_handler_t {
	void (*handler)(pkt_buff* pkt);
} eth_type_handler;

/* Future TODO: Based on the ETHER_TYPE mask, there may be collisions. Linux
 * points to a struct that calls exact protocol based on exact ethertype. */
static const eth_type_handler handlers[ETHER_TYPES] = {
	[0x0] = {
		.handler = ip4_recv,
	},
	[0x6] = {
		.handler = arp_recv,
	},
};

/* Print general info of a received ethernet frame.
 * This will the source and destination MAC addresses, as well as
 * the ethertype. TX function does practicall the exact same thing. */
static void print_eth_rx(pkt_buff* pkt) {
	/* Cast the pkt_buff data to an eth frame. */
	eth_frame* eth_frm = (eth_frame*) pkt -> data;
	terminal_setcolor(VGA_COLOR_LIGHT_GREEN);

	/* This makes things a little easier to work with. */
	uint8_t* src = eth_frm -> src;
	uint8_t* dst = eth_frm -> dest;
	eth_print("ETH[RX] %X:%X:%X:%X:%X:%X -> %X:%X:%X:%X:%X:%X, EtherType: ",
			src[0], src[1], src[2], src[3], src[4], src[5],
			dst[0], dst[1], dst[2], dst[3], dst[4], dst[5]);
	/* Depending on what is stored in the Ethertype, print the relevant info. */
	uint16_t type = ntohs(eth_frm -> type);
	switch(type) {
		case 0x0800: 
			eth_print("IPv4");
			break;
		case 0x806: 
			eth_print("ARP");
			break;
		default:
			eth_print("UNKNWON");
	}
	eth_print("\n");
	terminal_setcolor(VGA_COLOR_WHITE);
}
static void print_eth_tx(pkt_buff* pkt) {
	/* If confused, look at the function above. */
	eth_frame* eth_frm = (eth_frame*) pkt -> data;
	terminal_setcolor(VGA_COLOR_LIGHT_GREEN);

	uint8_t* src = eth_frm -> src;
	uint8_t* dst = eth_frm -> dest;
	eth_print("ETH[TX] %X:%X:%X:%X:%X:%X -> %X:%X:%X:%X:%X:%X, EtherType: ",
			src[0], src[1], src[2], src[3], src[4], src[5],
			dst[0], dst[1], dst[2], dst[3], dst[4], dst[5]);
	uint16_t type = ntohs(eth_frm -> type);
	switch(type) {
		case 0x0800: 
			eth_print("IPv4");
			break;
		case 0x806: 
			eth_print("ARP");
			break;
		default:
			eth_print("UNKNWON");
	}
	eth_print("\n");
	terminal_setcolor(VGA_COLOR_WHITE);
}

/* Print the ethernet frame info.
 * This will stick around but is not going to be used. */
void print_eth_info(eth_frame* eth) {
	/* Print destination MAC address. */
	eth_print("Dest: ");
	for(size_t dst = 0; dst < 6; dst++) {
		eth_print("%x:", *((eth -> dest) + dst));
	}
	
	/* Print source MAC address. */
	kprintf("\nSrc: ");
	for(size_t src = 0; src < 6; src++) {
		eth_print("%x:", *((eth -> src) + src));
	}

	/* Print EtherType */
	eth_print("\nEtherType: %x\n", ntohs(eth -> type));
}
/* Receive an ethernet frame from the layer below */
static void eth_recv(pkt_buff* pkt) {
	/* Cast and call correct protocol based on Ethertype */
	eth_frame* frame = (eth_frame*) pkt -> data;
	uint16_t ether_type = ntohs(frame -> type);

	/* Set the MAC address of the Sender. */
	memcpy(pkt -> MAC, frame -> src, sizeof(pkt -> MAC));
	print_eth_rx(pkt);

	/* Move the data to the next location */
	pkt_buff_pull(pkt, sizeof(eth_frame));

	/* Call L3 receive protocl. */
	handlers[ether_type & ETHER_MASK].handler(pkt);
}

/* Send an ethernet frame */
void eth_send(pkt_buff* pkt) {
	/* Malloc an eth frame, memcpy, and send off. */
	pkt_buff_push(pkt, sizeof(eth_frame));
	eth_frame* frame = (eth_frame*) pkt -> data;
	
	/* Increment the size field by the size of ethernet frame */
	pkt -> size += sizeof(eth_frame);

	/* Build the Ethernet frame */
	memcpy(frame -> dest, pkt -> MAC, sizeof(pkt -> MAC));
	memcpy(frame -> src, get_mac(), sizeof(pkt -> MAC));
	frame -> type = htons(pkt -> n_type);
	print_eth_tx(pkt);

	/* Send the frame to DD */
	eth_dev -> send(pkt);
}

/* Register a device driver to Ethernet. */
void register_net_dev(net_dev_t* net_dev) {
	eth_dev = net_dev;
	eth_dev -> recv = eth_recv;
}

uint8_t* get_mac() {
	return eth_dev -> MAC;
}


