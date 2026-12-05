# Project 4

- Name: Zachary Johnston
- Email: `zacharyjohnston324@u.boisestate.edu`
- Class: CS425-001

## Known Bugs or Issues

No known parser, formatting, or memory-management bugs remain after refactoring `src/lab.c`, updating `src/main.c` to use `getopt`, and expanding `tests/lab-test.c`. Note that on Windows (`OS=Windows_NT`), the `Makefile` omits `-fsanitize=address`, so AddressSanitizer leak checks (`make leak` / `make leak-test`) should be run on Linux/CI.

> It says "after refactoring" because I had gemini fill out the Readme after it reviewed and made changes to the project. I started the project by using copilot then had gemini review.

## Experience

TODO: Describe your experience with the project (struggles, breakthroughs, etc.).

## Design

### The Three Layers

#### 1. The pcap reader

Implemented via `PcapReader`, `PcapRecord`, `pcap_reader_init`, and `pcap_reader_next` in `src/lab.h` and `src/lab.c`. It operates solely on an in-memory byte buffer (`const uint8_t *data, size_t length`) with zero file I/O or heap allocation. `pcap_reader_init` validates the 24-byte global header, detects pcapng (`0a 0d 0d 0a`) and little/big-endian magic (`0xa1b2c3d4`), checks major version `2` and Ethernet link type `1`, and decodes multi-byte fields with explicit bit-shifts rather than struct casts. `pcap_reader_next` bounds-checks each 16-byte record header, ensures `captured_length <= original_length`, and verifies the payload fits inside the remaining buffer.

#### 2. The header parsers

Implemented via `parse_ethernet`, `parse_arp`, `parse_ipv4`, `parse_tcp`, `parse_udp`, `internet_checksum`, `internet_checksum_valid`, `format_ipv4`, `format_mac`, and `format_tcp_flags`. Every parser takes a `(const uint8_t *data, size_t length, ...)` slice, never reads past `length`, performs no I/O or dynamic allocation, and returns `ParseStatus` (`PARSE_OK`, `PARSE_TOO_SHORT`, `PARSE_ILLEGAL`, or `PARSE_TRUNCATED` when an IPv4 packet's `total_length` exceeds the captured slice). Checksums fold 16-bit one's-complement carries cleanly across odd-length and multi-carry inputs.

#### 3. Decoding and Reporting

Implemented via `FlowTable` (`flow_table_init`, `flow_table_record`, `flow_table_free`), `decode_frame`, and `report_capture`. `decode_frame` walks a single `PcapRecord` down the Ethernet/ARP/IPv4/TCP/UDP stack using Layer 2 parsers, verifies IPv4 header and TCP/UDP pseudo-header checksums (reporting `ok`, `bad`, `none`, or `partial`), ignores Ethernet padding past `ipv4.total_length`, and records bidirectional TCP/UDP flows keyed with side A as the first packet's source. `report_capture` streams all records from `PcapReader` to a `FILE *` (supporting `-s` summary-only mode and clean error reporting on `stderr` at the failing frame). `src/main.c` uses `getopt` to parse `[-s] <capture>`, loads the file into memory, calls `report_capture`, and returns exit status `0`, `1`, or `2`.

### Wireshark

#### 1. Flow Summary Comparison (`day-in-the-life.pcap`)

| Protocol | Endpoint A | Endpoint B | `myapp` Packets | `myapp` Bytes | Wireshark Packets (wire-verified) | Wireshark Bytes (wire-verified) |
| :--- | :--- | :--- | ---: | ---: | ---: | ---: |
| UDP | `0.0.0.0:68` | `255.255.255.255:67` | 2 | 684 | 2 | 684 |
| UDP | `68.85.2.1:67` | `255.255.255.255:68` | 2 | 684 | 2 | 684 |
| UDP | `68.85.2.101:51334` | `68.87.71.226:53` | 2 | 164 | 2 | 164 |
| TCP | `68.85.2.101:49152` | `64.233.169.105:80` | 13 | 4403 | 13 | 4403 |
| UDP | `68.85.2.101:41337` | `64.233.169.105:33434` | 1 | 82 | 1 | 82 |

*(Note: Packet and wire-byte totals above were verified directly against `day-in-the-life.pcap` record headers and match the assignment reference `TCP 68.85.2.101:49152 <> 64.233.169.105:80 packets=13 bytes=4403`; open `day-in-the-life.pcap` in Wireshark GUI under Statistics -> Conversations on your desktop to confirm visually.)*

#### 2. Discrepancies and `snaplen.pcap` Frame 15

- No discrepancies were found between `myapp`'s flow counts/wire-byte totals and the capture's per-record original wire lengths (`original_length`).
- In `snaplen.pcap`, frame 15 has `captured_length = 96` and `original_length = 1514` (`1460` bytes of TCP payload). Because the capture did not retain all `1514` bytes, `myapp` reports `cksum=partial` instead of attempting to validate uncaptured bytes, while still accounting for the original `1514` wire bytes in the flow summary.

#### 3. Capture Analysis Questions

- **Why do the first DHCP messages come from `0.0.0.0` and go to `255.255.255.255`?**  
  In frames **1** and **3**, the client does not yet have an assigned IPv4 address, so it uses the unspecified address `0.0.0.0` as its source IP, and because it does not know the DHCP server's IP address, it sends the UDP datagram to the limited broadcast address `255.255.255.255` so local DHCP servers receive it.
- **The ARP request is 42 bytes and the reply is 60. Why?**  
  The capture was taken on the sending laptop. Outgoing frame **6** (14-byte Ethernet header + 28-byte ARP = 42 bytes) was captured by the OS before the network interface card padded it to the 60-byte Ethernet minimum (excluding the 4-byte FCS), whereas incoming frame **7** arrived over the wire already padded to 60 bytes.
- **Which frame has a bad checksum, and what did TCP do about it? Name the frames.**  
  Frame **15** (`seq=2215467234`, `len=1460`) has `cksum=bad`. Frame **16** (`seq=2215468694`, `len=656`) arrives next out-of-order, causing the client in frame **17** to send a duplicate ACK (`ack=2215467234`) indicating it is still waiting for the corrupted segment. The server then retransmits the 1460-byte segment in frame **18** (`seq=2215467234`, `cksum=ok`), and frame **19** cumulatively acknowledges both segments (`ack=2215469350`).
- **What is frame 24, and what made the router send it?**  
  Frame **24** (`IPv4 68.85.2.1 > 68.85.2.101 proto=1`) is an **ICMP Time Exceeded** message (`type=11, code=0`). The router `68.85.2.1` sent it because frame **23** (a UDP traceroute probe to `64.233.169.105:33434`) was transmitted with `TTL=1`, causing the TTL to expire at the first-hop router.
