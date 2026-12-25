#include <stdint.h>
#include <stddef.h>

#include <lib/kprintf.h>
#include <lib/string.h>

#include <mm/heap.h>

#include <net/ip4.h>
#include <net/eth.h>
#include <net/byteorder.h>
#include <net/icmp.h>
#include <net/net.h>
#include <net/udp.h>

#include <drivers/terminal.h>

/* This is going to be turned ON by default, along with ARP and ICMP 
 * at their respective layers. */
#define PRINT_UDP_INFO

#ifdef PRINT_UDP_INFO
	#define udp_print(...) kprintf(__VA_ARGS__)
#else
	#define udp_print(...) do { } while (0)
#endif

/* TODO: The next networking milestone after this is going to be either
 * TCP or user space sockets... but I am still a ways from that. 
 * For now, the kernel can pass UDP datagrams around */

/* Formatted for printing received UDP packets. */
static void print_udp_rx(pkt_buff* pkt) {
	/* Cast data to a udp packet. */
	udp_packet* udp_pkt = (udp_packet*) pkt -> data;
	terminal_setcolor(VGA_COLOR_MAGENTA);

	/* RX indicates reception.
	 * Then, print the sending IP:PORT -> Recieving :PORT.
	 * The sending IP is not really known to this level yet... so we only print
	 * the port. */
	uint16_t s_port = ntohs(udp_pkt -> s_port);
	uint16_t d_port = ntohs(udp_pkt -> d_port);
	uint16_t len = ntohs(udp_pkt -> length);
	/* Length also accounts for header length (which is 8 bytes). */
	uint16_t pkt_len = len - 8;
	udp_print("UDP[RX] %d.%d.%d.%d:%d -> :%d, Msg Length: %d, Message: ", 
			pkt -> IP[0], pkt -> IP[1], pkt -> IP[2], pkt -> IP[3], 
			s_port, d_port, pkt_len);
	/* Print the message.
	 * In the case of this being empty, skip it. */
	if(pkt_len) {
		for(int pos = 0; pos < pkt_len; pos++) {
			char c = (char) *(udp_pkt -> payload + pos);
			/* Only print alphanumeric characters. */
			if(c > 31 && c < 127) udp_print("%c", c);
		}
	}
	udp_print("\n");
	terminal_setcolor(VGA_COLOR_WHITE);
}

/* Formatted for printing sent UDP packets. */
static void print_udp_tx(pkt_buff* pkt) {
	/* Cast data to a udp packet. */
	udp_packet* udp_pkt = (udp_packet*) pkt -> data;
	terminal_setcolor(VGA_COLOR_MAGENTA);

	/* This does the exact same thing as above, but we print some additional
	 * info. */
	uint16_t s_port = ntohs(udp_pkt -> s_port);
	uint16_t d_port = ntohs(udp_pkt -> d_port);
	uint16_t len = ntohs(udp_pkt -> length);
	uint16_t pkt_len = len - 8;
	udp_print("UDP[TX] :%d -> %d.%d.%d.%d:%d, Msg Length: %d, Message: ", 
			s_port, pkt -> IP[0], pkt -> IP[1], pkt -> IP[2], pkt -> IP[3], 
			d_port, pkt_len);
	if(pkt_len) {
		for(int pos = 0; pos < pkt_len; pos++) {
			char c = (char) *(udp_pkt -> payload + pos);
			/* Only print alphanumeric characters. */
			if(c > 31 && c < 127) udp_print("%c", c);
		}
	}
	udp_print("\n");
	terminal_setcolor(VGA_COLOR_WHITE);
}

/* General UDP Packet info */
static void print_udp_info(udp_packet* packet) {
	/* Remember Net -> Host endianess! */
	uint16_t s_port = ntohs(packet -> s_port);
	uint16_t d_port = ntohs(packet -> d_port);
	udp_print("S PORT: %d, D PORT %d \n", s_port, d_port);

	uint16_t len = ntohs(packet -> length);
	uint16_t chksm = ntohs(packet -> chksm);
	udp_print("LEN: %d, CHKSM: %d \n", len, chksm);

	/* Calculate the length of the payload (Header is 8 bytes)*/
	uint16_t p_len = len - 0x8;
	for(size_t pos = 0; pos < p_len; pos++) {
		udp_print("%c", *(packet -> payload + pos));
	}
	udp_print("\n");
}


/* Receive a UDP Datagram from the network layer. */
void udp_recv(pkt_buff* pkt) {
	/* Print the reception of a UDP packet */
	print_udp_rx(pkt);

	/* Echo the request */
	udp_send(pkt);
}

/* FIXME: This acts as an echo rn, fix in the future... */ 
/* Send the UDP Datagram to the Network Layer.
 *
 * Lol -- this needs fixing, specifically how we resued a pkt_buff.*/
void udp_send(pkt_buff* pkt) {
	/* Cast data to a udp datagram */
	udp_packet* udp_pkt = (udp_packet*) pkt -> data;

	/* Set relevant packet metadata */
	pkt -> t_type = TRANS_UDP;
	pkt -> size = ntohs(udp_pkt -> length);

	/* Swap the src and destination ports */
	uint16_t temp = udp_pkt -> s_port;
	udp_pkt -> s_port = udp_pkt -> d_port;
	udp_pkt -> d_port = temp;
	udp_pkt -> chksm = 0x0;
	print_udp_tx(pkt);

	ip4_send(pkt);
}



