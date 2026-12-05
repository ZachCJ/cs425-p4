#ifndef LAB_H
#define LAB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* =========================================================================
 * Layer 1: In-memory pcap reader
 * ========================================================================= */

/** Status codes returned by the in-memory pcap reader. */
typedef enum {
    PCAP_OK = 0,
    PCAP_END,
    PCAP_ERROR
} PcapStatus;

/** State for iterating records in an in-memory pcap capture buffer. */
typedef struct {
    const uint8_t *data;
    size_t length;
    size_t offset;
    size_t snaplen;
    int little_endian;
    bool initialized;
} PcapReader;

/** Single captured frame record returned by pcap_reader_next. */
typedef struct {
    uint32_t ts_sec;
    uint32_t ts_usec;
    uint32_t captured_length;
    uint32_t original_length;
    const uint8_t *data;
} PcapRecord;

/**
 * Validate a 24-byte pcap file header in memory and initialize reader.
 */
PcapStatus pcap_reader_init(PcapReader *reader, const uint8_t *data, size_t length,
                            char *error, size_t error_size);

/**
 * Read the next 16-byte record header and slice its frame payload from memory.
 */
PcapStatus pcap_reader_next(PcapReader *reader, PcapRecord *record,
                            char *error, size_t error_size);

/* =========================================================================
 * Layer 2: Bounded header parsers, checksums, and formatters
 * ========================================================================= */

/** Status codes returned by individual protocol header parsers. */
typedef enum {
    PARSE_OK = 0,
    PARSE_TOO_SHORT,
    PARSE_ILLEGAL,
    PARSE_TRUNCATED
} ParseStatus;

/** Decoded Ethernet II header fields. */
typedef struct {
    uint16_t ether_type;
} EthernetHeader;

/** Decoded ARP header fields for IPv4 over Ethernet. */
typedef struct {
    uint16_t hardware_type;
    uint16_t protocol_type;
    uint8_t hardware_length;
    uint8_t protocol_length;
    uint16_t operation;
    uint8_t sender_mac[6];
    uint32_t sender_ip;
    uint8_t target_mac[6];
    uint32_t target_ip;
} ArpHeader;

/** Decoded IPv4 header fields. */
typedef struct {
    uint8_t header_length;
    uint8_t protocol;
    uint16_t total_length;
    uint16_t identification;
    uint16_t fragment_field;
    uint32_t source_ip;
    uint32_t destination_ip;
} IPv4Header;

/** Decoded TCP header fields. */
typedef struct {
    uint16_t source_port;
    uint16_t destination_port;
    uint32_t sequence;
    uint32_t acknowledgment;
    uint8_t header_length;
    uint16_t flags;
    uint16_t window;
} TCPHeader;

/** Decoded UDP header fields. */
typedef struct {
    uint16_t source_port;
    uint16_t destination_port;
    uint16_t length;
    uint16_t checksum;
} UDPHeader;

/** Parse an Ethernet header from data[0..length). */
ParseStatus parse_ethernet(const uint8_t *data, size_t length, EthernetHeader *header);

/** Parse an ARP header (Ethernet/IPv4) from data[0..length). */
ParseStatus parse_arp(const uint8_t *data, size_t length, ArpHeader *header);

/**
 * Parse an IPv4 header from data[0..length).
 * Returns PARSE_TRUNCATED (after filling header) if total_length > length.
 */
ParseStatus parse_ipv4(const uint8_t *data, size_t length, IPv4Header *header);

/** Parse a TCP header from data[0..length). */
ParseStatus parse_tcp(const uint8_t *data, size_t length, TCPHeader *header);

/** Parse a UDP header from data[0..length). */
ParseStatus parse_udp(const uint8_t *data, size_t length, UDPHeader *header);

/** Compute the 16-bit one's-complement Internet checksum over data[0..length). */
uint16_t internet_checksum(const uint8_t *data, size_t length);

/** Return true if data[0..length) verifies under the Internet checksum. */
bool internet_checksum_valid(const uint8_t *data, size_t length);

/** Format a host-order IPv4 address as dotted-quad ASCII into output. */
void format_ipv4(uint32_t address, char *output, size_t output_size);

/** Format a 6-byte MAC address as lowercase colon-separated hex into output. */
void format_mac(const uint8_t *address, char *output, size_t output_size);

/** Format TCP header flags in F S R P U E W . order (or "none") into output. */
void format_tcp_flags(uint16_t flags, char *output, size_t output_size);

/* =========================================================================
 * Layer 3: Frame decoding, flow table, and capture reporting
 * ========================================================================= */

/** Bidirectional TCP or UDP conversation statistics. */
typedef struct {
    uint8_t protocol;
    uint32_t ip_a;
    uint16_t port_a;
    uint32_t ip_b;
    uint16_t port_b;
    uint32_t packets;
    uint64_t bytes;
} Flow;

/** Ordered dynamic array of unique flows seen in a capture. */
typedef struct {
    Flow *items;
    size_t count;
    size_t capacity;
} FlowTable;

/** Status codes returned by report_capture. */
typedef enum {
    REPORT_OK = 0,
    REPORT_PCAP_ERROR
} ReportStatus;

/** Initialize an empty FlowTable. */
void flow_table_init(FlowTable *table);

/** Release memory held by table and reset it to empty. */
void flow_table_free(FlowTable *table);

/** Record one TCP/UDP packet into table, creating the flow if unseen. */
Flow *flow_table_record(FlowTable *table, uint8_t protocol,
                        uint32_t src_ip, uint16_t src_port,
                        uint32_t dst_ip, uint16_t dst_port,
                        uint32_t original_length);

/**
 * Decode a single captured frame down the protocol stack into line and,
 * when flows is non-NULL, record TCP/UDP conversations.
 */
void decode_frame(const PcapRecord *record, FlowTable *flows,
                  char *line, size_t line_size);

/** Decode an entire in-memory pcap capture and write the report to output. */
ReportStatus report_capture(const uint8_t *data, size_t length, FILE *output,
                            FILE *error, bool summary_only);

#endif // LAB_H
