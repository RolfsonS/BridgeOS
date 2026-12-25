#include <stdint.h>
#include <stddef.h>

#include <lib/kprintf.h>

#include <mm/heap.h>

#include <net/ip4.h>
#include <net/eth.h>
#include <net/byteorder.h>
#include <net/icmp.h>
#include <net/net.h>

/* This will be turned ON by default. */
#define PRINT_ICMP_INFO

#ifdef PRINT_ICMP_INFO
	#define icmp_print(...) kprintf(__VA_ARGS__)
#else 
	#define icmp_print(...) do { } while (0)
#endif

/* Start with 16 ICMP types. */
#define ICMP_TYPES	0xF
static void icmp_echo_req(pkt_buff* pkt);

/* Similar to ETH and IP4, use an array indexed based on ICMP Type. */
typedef struct icmp_handler_t {
	void (*handler) (pkt_buff* pkt);
} icmp_handler;

static const icmp_handler handlers[ICMP_TYPES] = {
	[ECHO_REQUEST] = {
		.handler = icmp_echo_req,
	},
};

/* General ICMP packet printing, used for debugging. */
static void print_icmp_info(icmp_packet* packet) {
	uint8_t t = packet -> type;
	uint8_t c = packet -> code;
	uint16_t chsm = ntohs(packet -> checksum);
	icmp_print("TYPE: %x, CODE: %x, CHKSM: %x\n", t, c, chsm);
}

/* Print reception and transmission of ICMP packets. */
static void print_icmp_rx(pkt_buff* pkt) {
	icmp_packet* icmp_pkt = (icmp_packet*) pkt -> data;
	uint8_t type = icmp_pkt -> type;
	switch(type) {
		case ECHO_REPLY:
			icmp_print("PING Reply From ");
			break;
		case ECHO_REQUEST:
			icmp_print("PING Request From ");
			break;
		default: 
			break;
	}
	uint8_t* ip = pkt -> IP;
	icmp_print("%d.%d.%d.%d \n", 
			ip[0], ip[1], ip[2], ip[3]);
}
static void print_icmp_tx(pkt_buff* pkt) {
	icmp_packet* icmp_pkt = (icmp_packet*) pkt -> data;
	uint8_t type = icmp_pkt -> type;
	switch(type) {
		case ECHO_REPLY:
			icmp_print("PING Reply to ");
			break;
		case ECHO_REQUEST:
			icmp_print("PING Request to");
			break;
		default: 
			break;
	}
	uint8_t* ip = pkt -> IP;
	icmp_print("%d.%d.%d.%d \n", 
			ip[0], ip[1], ip[2], ip[3]);
}

static void icmp_echo_req(pkt_buff* pkt) {
	/* Cast the pkt_buff to an ICMP type */
	icmp_packet* icmp_pkt = (icmp_packet*) pkt -> data;

	/* Set type and code. */
	icmp_pkt -> type = ECHO_REPLY;
	icmp_pkt -> code = 0x0;
	
	/* Set checksum to 0, then compute the real checksum */
	icmp_pkt -> checksum = 0x0;
	icmp_pkt -> checksum = htons(inet_checksum(icmp_pkt, pkt -> trans_length));
		
	/* Set relevant pkt_buff meta data, incluing network layer type and size */
	pkt -> t_type = TRANS_ICMP;
	pkt -> size = pkt -> trans_length;
	print_icmp_tx(pkt);

	/* Send this IP stack. */
	ip4_send(pkt);
}

/* Receive data from IP4 layer */
void icmp_recv(pkt_buff* pkt) {
	/* Cast to ICMP packet, then make decision */
	icmp_packet* icmp_pkt = (icmp_packet*) pkt -> data;

	/* Check the type, pass to the correct layer (also may need to cast payload) */
	uint8_t type = icmp_pkt -> type;
	print_icmp_rx(pkt);
	handlers[type].handler(pkt);
}

/* Compute the Checksum of a packet */
uint16_t inet_checksum(void* data, size_t size) {
	uint8_t* entry = (uint8_t*) data;
	uint32_t sum = 0;

	/* Ones complement addition */
	while(size > 1) {
		sum += (entry[0] << 8) | entry[1];
		size -= 2;
		entry += 2;
	}

	/* If extra byte, add it with 0 appended */
	if(size) {
		sum += (entry[0] << 8);
	}

	/* Wrap the overflow back in */
	while (sum >> 16) {
		sum = (sum & 0xFFFF) + (sum >> 16);
	}

	return (uint16_t) ~sum;
}
