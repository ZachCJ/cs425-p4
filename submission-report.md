# Submission Report

- Submission generated at 12/05/2026 at 07:43:16

- Machine info: Linux runnervm5g69j 7.0.0-1020-azure #21-Ubuntu SMP PREEMPT Tue Oct 27 22:34:38 UTC 2026 x86_64 GNU/Linux

## Note to Students

Please read this report carefully before submission.
Ensure that all sections are complete and accurate.
Look for any errors in the build or test outputs.
If you find any issues, correct them before submitting.
Post any questions on the class discussion board for help.


---

## README

# Project 4

- Name: Zachary Johnston
- Email: `zacharyjohnston324@u.boisestate.edu`
- Class: CS425-001

## Known Bugs or Issues

No known parser, formatting, or memory-management bugs remain after refactoring `src/lab.c`, updating `src/main.c` to use `getopt`, and expanding `tests/lab-test.c`. Note that on Windows (`OS=Windows_NT`), the `Makefile` omits `-fsanitize=address`, so AddressSanitizer leak checks (`make leak` / `make leak-test`) should be run on Linux/CI.

> It says "after refactoring" because I had gemini fill out the Readme after it reviewed and made changes to the project. I started the project by using copilot then had gemini review.

## Experience

This actually went pretty smoothly for me but a large part of that is probably because I used AI. I took the time to put the [assignment](Assignment.md) into a markdown file. A new strategy I used with this project was having AI give a review of the implementation. Gemini was a harsh critic of copilot's work giving it a 75.5/100 (seen in [gemini review log](antigravity/geminiHydrogenReview.md)). I will say what copilot did was rough after a first glance because it had one very large function it called readPacket (or something similar) that did the whole program run, which didn't meet the modularity and testable criteria which is interesting because it had access to the same Assignment file that gemini did.

Essentially what I gathered this project is mainly about is replicating a use of Wireshark into a command line tool. We are extracting the file and multiple frame headers to parse through traffic information giving an output detailing the protocol, packet information, and relevant protocol parameters like the ethernet type.

I through the files making sure I understood everything that was going on for the most part and how the control flow of the program operated from the command line submission the output. I had a little scare when I saw it saving the headers to
a struct but then I saw it doing bit shifting to get the actual values of the headers.

A cool addition is that the makefile is able to be ran with powershell I had copilot help me with that addition. It still works with bash which I tested on onyx and will see again once I verify codespaces after writing.

## AI

An odd thing I noticed in main.c after both Copilot and Gemini modified the program is main was surrounded by "#ifndef TEST" which is a odd because it's not really necessary. The kindof error is in the commit: "Post Gemini Review and Changes" in the file "main.c". I removed the macro because it's unecessary redundancy.

Also a weird thing I've noticed with copilot is that is struggles to edit files that it did not make. When I started the
implementation with it: it deleted files and readded them inorder to start editting it. Antigravity did not have the same issue.

If you want to see my AI logs and documents I had them generate they are under [copilot](copilot/) for my copilot session logs and [antigravity](antigravity/) for my gemini changes. Antigravity is Google's CLI for interacting with Gemini. I used Gemini 4 Hydrogen on high.

I also find it funny that the review that Gemini gave for Copilot mentioned the bad documentation, and the documentation it left in my opinion was not that much better.

Another thing I noticed while writing the Experience section and going through the tasks again is at no point did either model's I used flag that the wireshark section required me to open wireshark so I went back opened up wireshark and verified whether it was correct and it was. The section that Gemini wrote held true to what I saw from wireshark in the screenshot I provided.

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

![Wireshark Frame 15 screenshot](Frame-15-screenshot.png)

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

---


## Build Output

This section was generated by running `make all` in the project root directory.

```bash
make BUILD=debug
make[1]: Entering directory '/home/runner/work/cs425-p4/cs425-p4'
mkdir -p build/debug
cc -g -O0 -DDEBUG -fno-omit-frame-pointer -fsanitize=address -c src/lab.c -o build/debug/lab.c.o
mkdir -p build/debug
cc -g -O0 -DDEBUG -fno-omit-frame-pointer -fsanitize=address -c src/main.c -o build/debug/main.c.o
cc -g -O0 -DDEBUG -fno-omit-frame-pointer -fsanitize=address build/debug/lab.c.o build/debug/main.c.o -o build/debug/myapp_d -fsanitize=address
make[1]: Leaving directory '/home/runner/work/cs425-p4/cs425-p4'
make BUILD=release
make[1]: Entering directory '/home/runner/work/cs425-p4/cs425-p4'
mkdir -p build/release
cc -Wall -Wextra -O2 -fPIE -MMD -MP -Wformat -Wformat=2 -Wconversion -Wsign-conversion -Wimplicit-fallthrough -fstack-protector-strong -Werror=format-security -Werror=implicit -Werror=incompatible-pointer-types -Werror=int-conversion -c src/lab.c -o build/release/lab.c.o
mkdir -p build/release
cc -Wall -Wextra -O2 -fPIE -MMD -MP -Wformat -Wformat=2 -Wconversion -Wsign-conversion -Wimplicit-fallthrough -fstack-protector-strong -Werror=format-security -Werror=implicit -Werror=incompatible-pointer-types -Werror=int-conversion -c src/main.c -o build/release/main.c.o
cc -Wall -Wextra -O2 -fPIE -MMD -MP -Wformat -Wformat=2 -Wconversion -Wsign-conversion -Wimplicit-fallthrough -fstack-protector-strong -Werror=format-security -Werror=implicit -Werror=incompatible-pointer-types -Werror=int-conversion build/release/lab.c.o build/release/main.c.o -o build/release/myapp 
make[1]: Leaving directory '/home/runner/work/cs425-p4/cs425-p4'
make BUILD=test
make[1]: Entering directory '/home/runner/work/cs425-p4/cs425-p4'
mkdir -p build/tests
cc -g -O0 -DTEST -fprofile-arcs -ftest-coverage -c src/lab.c -o build/tests/lab.c.o
mkdir -p build/tests
cc -g -O0 -DTEST -fprofile-arcs -ftest-coverage -c src/main.c -o build/tests/main.c.o
mkdir -p build/tests/
cc -g -O0 -DTEST -fprofile-arcs -ftest-coverage -c tests/lab-test.c -o build/tests/lab-test.c.o
mkdir -p build/tests/harness/
cc -g -O0 -DTEST -fprofile-arcs -ftest-coverage -c tests/harness/unity.c -o build/tests/harness/unity.c.o
cc -g -O0 -DTEST -fprofile-arcs -ftest-coverage build/tests/lab.c.o build/tests/main.c.o build/tests/lab-test.c.o build/tests/harness/unity.c.o -o build/tests/myapp_t -fprofile-arcs -ftest-coverage
make[1]: Leaving directory '/home/runner/work/cs425-p4/cs425-p4'
make BUILD=debug-test
make[1]: Entering directory '/home/runner/work/cs425-p4/cs425-p4'
mkdir -p build/debug-test
cc -g -O0 -DDEBUG -DTEST -fno-omit-frame-pointer -fsanitize=address -c src/lab.c -o build/debug-test/lab.c.o
mkdir -p build/debug-test
cc -g -O0 -DDEBUG -DTEST -fno-omit-frame-pointer -fsanitize=address -c src/main.c -o build/debug-test/main.c.o
mkdir -p build/debug-test/
cc -g -O0 -DDEBUG -DTEST -fno-omit-frame-pointer -fsanitize=address -c tests/lab-test.c -o build/debug-test/lab-test.c.o
mkdir -p build/debug-test/harness/
cc -g -O0 -DDEBUG -DTEST -fno-omit-frame-pointer -fsanitize=address -c tests/harness/unity.c -o build/debug-test/harness/unity.c.o
cc -g -O0 -DDEBUG -DTEST -fno-omit-frame-pointer -fsanitize=address build/debug-test/lab.c.o build/debug-test/main.c.o build/debug-test/lab-test.c.o build/debug-test/harness/unity.c.o -o build/debug-test/myapp_td -fsanitize=address
make[1]: Leaving directory '/home/runner/work/cs425-p4/cs425-p4'
Builds completed.
```

---

## Coverage Report

This section was generated by running `make report` in the project root directory.

```bash
make BUILD=test
make[1]: Entering directory '/home/runner/work/cs425-p4/cs425-p4'
make[1]: 'build/tests/myapp_t' is up to date.
make[1]: Leaving directory '/home/runner/work/cs425-p4/cs425-p4'
./build/tests/myapp_t
[1;34m------------------------------------------
[0m[1;34mP4 Wireshark Pcap Packet Processing Tests:
[0m[1;34m------------------------------------------
[0m[1;31m[1;32mtests/lab-test.c:758:testPcapLittleAndBigEndianRecords:PASS
[0m[1;31m[1;32mtests/lab-test.c:760:testPcapHeaderAndRecordErrors:PASS
[0m[1;31m[1;32mtests/lab-test.c:762:testEthernetAndArpParsers:PASS
[0m[1;31m[1;32mtests/lab-test.c:764:testIpv4TcpUdpParsers:PASS
[0m[1;31m[1;32mtests/lab-test.c:766:testChecksumsAndFormatters:PASS
[0m[1;31m[1;32mtests/lab-test.c:768:testFlowTableOperations:PASS
[0m[1;31m[1;32mtests/lab-test.c:770:testDecodeFrameAllMalformedAndProtocols:PASS
[0m[1;31m[1;32mtests/lab-test.c:772:testReportCaptureModesAndErrors:PASS
[0m
-----------------------
8 Tests 0 Failures 0 Ignored 
OK
mkdir -p ./build/report/html
mkdir -p ./build/report/txt
gcovr -r . --html --html-details --exclude-directories build/tests/harness --exclude '.*main\.c$' --exclude '.*test\.c$' -o ./build/report/html/coverage_report.html
gcovr -r . --txt                 --exclude-directories build/tests/harness --exclude '.*main\.c$' --exclude '.*test\.c$'
------------------------------------------------------------------------------
                           GCC Code Coverage Report
Directory: .
------------------------------------------------------------------------------
File                                         Lines     Exec  Cover   Missing
------------------------------------------------------------------------------
src/lab.c                                      422      422   100%
------------------------------------------------------------------------------
TOTAL                                          422      422   100%
------------------------------------------------------------------------------
```

---

## Address Sanitizer Report

This section was generated by running `make leak-test` in the project root directory.

```bash
make BUILD=debug-test
make[1]: Entering directory '/home/runner/work/cs425-p4/cs425-p4'
make[1]: 'build/debug-test/myapp_td' is up to date.
make[1]: Leaving directory '/home/runner/work/cs425-p4/cs425-p4'
ASAN_OPTIONS=detect_leaks=1 ./build/debug-test/myapp_td
[1;34m------------------------------------------
[0m[1;34mP4 Wireshark Pcap Packet Processing Tests:
[0m[1;34m------------------------------------------
[0m[1;31m[1;32mtests/lab-test.c:758:testPcapLittleAndBigEndianRecords:PASS
[0m[1;31m[1;32mtests/lab-test.c:760:testPcapHeaderAndRecordErrors:PASS
[0m[1;31m[1;32mtests/lab-test.c:762:testEthernetAndArpParsers:PASS
[0m[1;31m[1;32mtests/lab-test.c:764:testIpv4TcpUdpParsers:PASS
[0m[1;31m[1;32mtests/lab-test.c:766:testChecksumsAndFormatters:PASS
[0m[1;31m[1;32mtests/lab-test.c:768:testFlowTableOperations:PASS
[0m[1;31m[1;32mtests/lab-test.c:770:testDecodeFrameAllMalformedAndProtocols:PASS
[0m[1;31m[1;32mtests/lab-test.c:772:testReportCaptureModesAndErrors:PASS
[0m
-----------------------
8 Tests 0 Failures 0 Ignored 
OK
```

---

## Src Files
### lab.c

```c

#include "lab.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @author Zachary Johnston
 * @date 12-4-2026
 * @brief 
 *  This file contains all of the file parsing and processing relating to the wireshark mimicing functionality.
 * 
 * @details 
 *  The functions are organized by the layer as mentioned in task 2.
 *  The pcap reader saves the the headers into a struct after it finds them using shifts (it is done using the functions directly below)
 *  The header parsers fills in the a struct for each Ethernet, ARP, IPv4, TCP and UDP that takes a pointer and a length. It grabs
 *      the format specific data like "ack" for TCP or the "MAC" for ARP that is saved for later printout. 
 *  The decoding and reporting uses a flow struct which is a particular element on the table like a TCP packet which is filled through file parsing that 
 *      is organized through the flow table struct that is also built during the file parsing process after they are decoded.
 * 
 * Why the individul functions don't have comment: 
 *  one there are descriptors in lab.h, and I went through some of the control flow above. The comments I didn't do
 *  would've gone through the functions utility and what the params are. In most cases that I see it is pretty clear
 *  based on the naming and reading the code. Plus there are a lot of functions
 */

static uint16_t read_be16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
}

static uint32_t read_be32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
           ((uint32_t)data[2] << 8) | data[3];
}

static uint32_t read_le32(const uint8_t *data)
{
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

static uint16_t read_order16(const uint8_t *data, int little_endian)
{
    if (little_endian) {
        return (uint16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
    }
    return read_be16(data);
}

static uint32_t read_order32(const uint8_t *data, int little_endian)
{
    if (little_endian) {
        return read_le32(data);
    }
    return read_be32(data);
}

static void set_error(char *error, size_t error_size, const char *format, ...)
{
    va_list args;
    if (error == NULL || error_size == 0) {
        return;
    }
    va_start(args, format);
    (void)vsnprintf(error, error_size, format, args);
    va_end(args);
}

/* =========================================================================
 * Layer 1: In-memory pcap reader
 * ========================================================================= */

PcapStatus pcap_reader_init(PcapReader *reader, const uint8_t *data, size_t length,
                            char *error, size_t error_size)
{
    if (reader == NULL) {
        set_error(error, error_size, "invalid pcap reader");
        return PCAP_ERROR;
    }
    reader->initialized = false;
    reader->data = data;
    reader->length = length;
    reader->offset = 24;
    reader->snaplen = 0;
    reader->little_endian = 0;

    if (data == NULL) {
        set_error(error, error_size, "invalid pcap data buffer");
        return PCAP_ERROR;
    }
    if (length < 24) {
        set_error(error, error_size, "file is shorter than the 24 byte pcap header");
        return PCAP_ERROR;
    }
    if (data[0] == 0x0a && data[1] == 0x0d && data[2] == 0x0d && data[3] == 0x0a) {
        set_error(error, error_size, "file is pcapng, not pcap");
        return PCAP_ERROR;
    }

    if (data[0] == 0xd4 && data[1] == 0xc3 && data[2] == 0xb2 && data[3] == 0xa1) {
        reader->little_endian = 1;
    } else if (data[0] == 0xa1 && data[1] == 0xb2 && data[2] == 0xc3 && data[3] == 0xd4) {
        reader->little_endian = 0;
    } else {
        set_error(error, error_size, "invalid pcap magic number");
        return PCAP_ERROR;
    }

    uint16_t major = read_order16(data + 4, reader->little_endian);
    uint16_t minor = read_order16(data + 6, reader->little_endian);
    (void)minor;
    reader->snaplen = read_order32(data + 16, reader->little_endian);
    uint32_t link_type = read_order32(data + 20, reader->little_endian);

    if (major != 2) {
        set_error(error, error_size, "unsupported pcap major version %u", (unsigned)major);
        return PCAP_ERROR;
    }
    if (link_type != 1) {
        set_error(error, error_size, "pcap link type is %u, not Ethernet (1)", (unsigned)link_type);
        return PCAP_ERROR;
    }

    reader->initialized = true;
    return PCAP_OK;
}

PcapStatus pcap_reader_next(PcapReader *reader, PcapRecord *record,
                            char *error, size_t error_size)
{
    if (reader == NULL || !reader->initialized || record == NULL) {
        set_error(error, error_size, "pcap reader is not initialized");
        return PCAP_ERROR;
    }
    if (reader->offset == reader->length) {
        return PCAP_END;
    }
    if (reader->length - reader->offset < 16) {
        set_error(error, error_size, "record header runs past end of file");
        return PCAP_ERROR;
    }

    const uint8_t *header = reader->data + reader->offset;
    record->ts_sec = read_order32(header, reader->little_endian);
    record->ts_usec = read_order32(header + 4, reader->little_endian);
    record->captured_length = read_order32(header + 8, reader->little_endian);
    record->original_length = read_order32(header + 12, reader->little_endian);

    if (record->captured_length > record->original_length) {
        set_error(error, error_size, "captured length exceeds original length");
        return PCAP_ERROR;
    }
    if ((size_t)record->captured_length > reader->length - reader->offset - 16) {
        set_error(error, error_size, "record data runs past end of file");
        return PCAP_ERROR;
    }

    record->data = header + 16;
    reader->offset += 16 + record->captured_length;
    return PCAP_OK;
}

/* =========================================================================
 * Layer 2: Bounded header parsers, checksums, and formatters
 * ========================================================================= */

ParseStatus parse_ethernet(const uint8_t *data, size_t length, EthernetHeader *header)
{
    if (data == NULL || length < 14) {
        return PARSE_TOO_SHORT;
    }
    if (header != NULL) {
        header->ether_type = read_be16(data + 12);
    }
    return PARSE_OK;
}

ParseStatus parse_arp(const uint8_t *data, size_t length, ArpHeader *header)
{
    if (data == NULL || length < 28) {
        return PARSE_TOO_SHORT;
    }
    uint16_t hardware_type = read_be16(data);
    uint16_t protocol_type = read_be16(data + 2);
    uint8_t hardware_length = data[4];
    uint8_t protocol_length = data[5];
    if (hardware_type != 1 || protocol_type != 0x0800 ||
        hardware_length != 6 || protocol_length != 4) {
        return PARSE_ILLEGAL;
    }
    if (header != NULL) {
        header->hardware_type = hardware_type;
        header->protocol_type = protocol_type;
        header->hardware_length = hardware_length;
        header->protocol_length = protocol_length;
        header->operation = read_be16(data + 6);
        memcpy(header->sender_mac, data + 8, 6);
        header->sender_ip = read_be32(data + 14);
        memcpy(header->target_mac, data + 20, 6);
        header->target_ip = read_be32(data + 24);
    }
    return PARSE_OK;
}

ParseStatus parse_ipv4(const uint8_t *data, size_t length, IPv4Header *header)
{
    if (data == NULL || length < 20) {
        return PARSE_TOO_SHORT;
    }
    uint8_t version = data[0] >> 4;
    uint8_t ihl = data[0] & 0x0fu;
    if (version != 4 || ihl < 5) {
        return PARSE_ILLEGAL;
    }
    size_t header_bytes = (size_t)ihl * 4u;
    if (header_bytes > length) {
        return PARSE_TOO_SHORT;
    }
    uint16_t total_length = read_be16(data + 2);
    if (total_length < header_bytes) {
        return PARSE_ILLEGAL;
    }
    if (header != NULL) {
        header->header_length = ihl;
        header->protocol = data[9];
        header->total_length = total_length;
        header->identification = read_be16(data + 4);
        header->fragment_field = read_be16(data + 6);
        header->source_ip = read_be32(data + 12);
        header->destination_ip = read_be32(data + 16);
    }
    if (total_length > length) {
        return PARSE_TRUNCATED;
    }
    return PARSE_OK;
}

ParseStatus parse_tcp(const uint8_t *data, size_t length, TCPHeader *header)
{
    if (data == NULL || length < 20) {
        return PARSE_TOO_SHORT;
    }
    uint8_t data_offset = data[12] >> 4;
    if (data_offset < 5) {
        return PARSE_ILLEGAL;
    }
    size_t header_bytes = (size_t)data_offset * 4u;
    if (header_bytes > length) {
        return PARSE_TOO_SHORT;
    }
    if (header != NULL) {
        header->source_port = read_be16(data);
        header->destination_port = read_be16(data + 2);
        header->sequence = read_be32(data + 4);
        header->acknowledgment = read_be32(data + 8);
        header->header_length = data_offset;
        header->flags = data[13];
        header->window = read_be16(data + 14);
    }
    return PARSE_OK;
}

ParseStatus parse_udp(const uint8_t *data, size_t length, UDPHeader *header)
{
    if (data == NULL || length < 8) {
        return PARSE_TOO_SHORT;
    }
    uint16_t udp_length = read_be16(data + 4);
    if (udp_length < 8) {
        return PARSE_ILLEGAL;
    }
    if (header != NULL) {
        header->source_port = read_be16(data);
        header->destination_port = read_be16(data + 2);
        header->length = udp_length;
        header->checksum = read_be16(data + 6);
    }
    return PARSE_OK;
}

static uint32_t checksum_add_bytes(uint32_t sum, const uint8_t *data, size_t length)
{
    if (data == NULL) {
        return sum;
    }
    size_t i = 0;
    while (i + 1 < length) {
        sum += ((uint32_t)data[i] << 8) | data[i + 1];
        i += 2;
    }
    if (i < length) {
        sum += (uint32_t)data[i] << 8;
    }
    return sum;
}

static uint16_t checksum_fold(uint32_t sum)
{
    while ((sum >> 16) != 0) {
        sum = (sum & 0xffffu) + (sum >> 16);
    }
    return (uint16_t)sum;
}

uint16_t internet_checksum(const uint8_t *data, size_t length)
{
    uint16_t folded = checksum_fold(checksum_add_bytes(0, data, length));
    return (uint16_t)~folded;
}

bool internet_checksum_valid(const uint8_t *data, size_t length)
{
    return checksum_fold(checksum_add_bytes(0, data, length)) == 0xffffu;
}

void format_ipv4(uint32_t address, char *output, size_t output_size)
{
    if (output == NULL || output_size == 0) {
        return;
    }
    (void)snprintf(output, output_size, "%u.%u.%u.%u",
                   (unsigned)((address >> 24) & 0xffu),
                   (unsigned)((address >> 16) & 0xffu),
                   (unsigned)((address >> 8) & 0xffu),
                   (unsigned)(address & 0xffu));
}

void format_mac(const uint8_t *address, char *output, size_t output_size)
{
    if (address == NULL || output == NULL || output_size == 0) {
        return;
    }
    (void)snprintf(output, output_size, "%02x:%02x:%02x:%02x:%02x:%02x",
                   (unsigned)address[0], (unsigned)address[1], (unsigned)address[2],
                   (unsigned)address[3], (unsigned)address[4], (unsigned)address[5]);
}

void format_tcp_flags(uint16_t flags, char *output, size_t output_size)
{
    static const char letters[] = {'F', 'S', 'R', 'P', 'U', 'E', 'W'};
    static const uint16_t bits[] = {0x001u, 0x002u, 0x004u, 0x008u,
                                     0x020u, 0x040u, 0x080u};
    if (output == NULL || output_size == 0) {
        return;
    }
    char text[16];
    size_t used = 0;
    for (size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); ++i) {
        if ((flags & bits[i]) != 0) {
            text[used++] = letters[i];
        }
    }
    if ((flags & 0x010u) != 0) {
        text[used++] = '.';
    }
    if (used == 0) {
        (void)snprintf(output, output_size, "none");
        return;
    }
    text[used] = '\0';
    (void)snprintf(output, output_size, "%s", text);
}

/* =========================================================================
 * Layer 3: Flow table, frame decoding, and capture reporting
 * ========================================================================= */

void flow_table_init(FlowTable *table)
{
    if (table == NULL) {
        return;
    }
    table->items = NULL;
    table->count = 0;
    table->capacity = 0;
}

void flow_table_free(FlowTable *table)
{
    if (table == NULL) {
        return;
    }
    free(table->items);
    table->items = NULL;
    table->count = 0;
    table->capacity = 0;
}

Flow *flow_table_record(FlowTable *table, uint8_t protocol,
                        uint32_t src_ip, uint16_t src_port,
                        uint32_t dst_ip, uint16_t dst_port,
                        uint32_t original_length)
{
    if (table == NULL) {
        return NULL;
    }
    Flow *flow = NULL;
    for (size_t i = 0; i < table->count; ++i) {
        Flow *candidate = &table->items[i];
        if (candidate->protocol != protocol) {
            continue;
        }
        bool forward = (candidate->ip_a == src_ip && candidate->port_a == src_port &&
                        candidate->ip_b == dst_ip && candidate->port_b == dst_port);
        bool reverse = (candidate->ip_a == dst_ip && candidate->port_a == dst_port &&
                        candidate->ip_b == src_ip && candidate->port_b == src_port);
        if (forward || reverse) {
            flow = candidate;
            break;
        }
    }
    if (flow == NULL) {
        if (table->count == table->capacity) {
            size_t next = table->capacity == 0 ? 8 : table->capacity * 2;
            Flow *next_items = (Flow *)realloc(table->items, next * sizeof(Flow));
            if (next_items == NULL) { // GCOVR_EXCL_START
                return NULL;
            } // GCOVR_EXCL_STOP
            table->items = next_items;
            table->capacity = next;
        }
        flow = &table->items[table->count++];
        memset(flow, 0, sizeof(*flow));
        flow->protocol = protocol;
        /* Keep side A as the source of the first packet of the flow. */
        flow->ip_a = src_ip;
        flow->port_a = src_port;
        flow->ip_b = dst_ip;
        flow->port_b = dst_port;
    }
    ++flow->packets;
    flow->bytes += original_length;
    return flow;
}

static bool transport_checksum_is_valid(uint32_t source_ip, uint32_t destination_ip,
                                        uint8_t protocol, uint16_t length,
                                        const uint8_t *segment, size_t segment_length)
{
    uint32_t sum = 0;
    sum += (source_ip >> 16) & 0xffffu;
    sum += source_ip & 0xffffu;
    sum += (destination_ip >> 16) & 0xffffu;
    sum += destination_ip & 0xffffu;
    sum += protocol;
    sum += length;
    sum = checksum_add_bytes(sum, segment, segment_length);
    return checksum_fold(sum) == 0xffffu;
}

static void decode_arp_frame(const uint8_t *data, size_t length,
                             char *line, size_t line_size)
{
    ArpHeader arp;
    if (parse_arp(data, length, &arp) != PARSE_OK) {
        (void)snprintf(line, line_size, "malformed ARP");
        return;
    }
    if (arp.operation == 1) {
        char target_ip[16];
        char sender_ip[16];
        format_ipv4(arp.target_ip, target_ip, sizeof(target_ip));
        format_ipv4(arp.sender_ip, sender_ip, sizeof(sender_ip));
        (void)snprintf(line, line_size, "ARP request who-has %s tell %s",
                       target_ip, sender_ip);
    } else if (arp.operation == 2) {
        char sender_ip[16];
        char sender_mac[18];
        format_ipv4(arp.sender_ip, sender_ip, sizeof(sender_ip));
        format_mac(arp.sender_mac, sender_mac, sizeof(sender_mac));
        (void)snprintf(line, line_size, "ARP reply %s is-at %s",
                       sender_ip, sender_mac);
    } else {
        (void)snprintf(line, line_size, "ARP op=%u", (unsigned)arp.operation);
    }
}

static void decode_tcp_segment(const IPv4Header *ipv4, const char *source_ip,
                               const char *destination_ip, const uint8_t *l4,
                               size_t l4_available, size_t l4_ip_length,
                               uint32_t original_length, FlowTable *flows,
                               char *line, size_t line_size)
{
    TCPHeader tcp;
    if (parse_tcp(l4, l4_available, &tcp) != PARSE_OK) {
        (void)snprintf(line, line_size, "malformed TCP");
        return;
    }
    size_t tcp_header_bytes = (size_t)tcp.header_length * 4u;
    size_t tcp_payload = l4_ip_length - tcp_header_bytes;
    bool partial = l4_available < l4_ip_length;
    const char *checksum_text;
    if (partial) {
        checksum_text = "partial";
    } else if (transport_checksum_is_valid(ipv4->source_ip, ipv4->destination_ip,
                                           6, (uint16_t)l4_ip_length,
                                           l4, l4_ip_length)) {
        checksum_text = "ok";
    } else {
        checksum_text = "bad";
    }

    char flags[16];
    format_tcp_flags(tcp.flags, flags, sizeof(flags));
    (void)snprintf(line, line_size,
                   "TCP %s:%u > %s:%u [%s] seq=%u ack=%u win=%u len=%u cksum=%s",
                   source_ip, (unsigned)tcp.source_port,
                   destination_ip, (unsigned)tcp.destination_port,
                   flags, (unsigned)tcp.sequence, (unsigned)tcp.acknowledgment,
                   (unsigned)tcp.window, (unsigned)tcp_payload, checksum_text);
    (void)flow_table_record(flows, 6, ipv4->source_ip, tcp.source_port,
                            ipv4->destination_ip, tcp.destination_port,
                            original_length);
}

static void decode_udp_datagram(const IPv4Header *ipv4, const char *source_ip,
                                const char *destination_ip, const uint8_t *l4,
                                size_t l4_available, size_t l4_ip_length,
                                uint32_t original_length, FlowTable *flows,
                                char *line, size_t line_size)
{
    UDPHeader udp;
    if (parse_udp(l4, l4_available, &udp) != PARSE_OK ||
        udp.length > l4_ip_length) {
        (void)snprintf(line, line_size, "malformed UDP");
        return;
    }

    size_t udp_payload = (size_t)udp.length - 8u;
    bool partial = l4_available < udp.length;
    const char *checksum_text;
    if (udp.checksum == 0) {
        checksum_text = "none";
    } else if (partial) {
        checksum_text = "partial";
    } else if (transport_checksum_is_valid(ipv4->source_ip, ipv4->destination_ip,
                                           17, udp.length, l4, udp.length)) {
        checksum_text = "ok";
    } else {
        checksum_text = "bad";
    }

    (void)snprintf(line, line_size,
                   "UDP %s:%u > %s:%u len=%u cksum=%s",
                   source_ip, (unsigned)udp.source_port,
                   destination_ip, (unsigned)udp.destination_port,
                   (unsigned)udp_payload, checksum_text);
    (void)flow_table_record(flows, 17, ipv4->source_ip, udp.source_port,
                            ipv4->destination_ip, udp.destination_port,
                            original_length);
}

static void decode_ipv4_frame(const PcapRecord *record, FlowTable *flows,
                              char *line, size_t line_size)
{
    const uint8_t *ip = record->data + 14;
    size_t ip_captured = record->captured_length - 14;
    bool snap_truncated = record->captured_length < record->original_length;
    IPv4Header ipv4;
    ParseStatus ip_status = parse_ipv4(ip, ip_captured, &ipv4);

    if (ip_status == PARSE_TOO_SHORT || ip_status == PARSE_ILLEGAL ||
        (ip_status == PARSE_TRUNCATED && !snap_truncated)) {
        (void)snprintf(line, line_size, "malformed IPv4");
        return;
    }

    char source_ip[16];
    char destination_ip[16];
    format_ipv4(ipv4.source_ip, source_ip, sizeof(source_ip));
    format_ipv4(ipv4.destination_ip, destination_ip, sizeof(destination_ip));

    size_t ihl_bytes = (size_t)ipv4.header_length * 4u;
    if (!internet_checksum_valid(ip, ihl_bytes)) {
        (void)snprintf(line, line_size,
                       "IPv4 %s > %s proto=%u bad-header-cksum",
                       source_ip, destination_ip, (unsigned)ipv4.protocol);
        return;
    }
    if ((ipv4.fragment_field & 0x3fffu) != 0) {
        (void)snprintf(line, line_size,
                       "IPv4 %s > %s proto=%u fragment",
                       source_ip, destination_ip, (unsigned)ipv4.protocol);
        return;
    }

    size_t ip_available = ip_captured < ipv4.total_length ? ip_captured : ipv4.total_length;
    const uint8_t *l4 = ip + ihl_bytes;
    size_t l4_available = ip_available - ihl_bytes;
    size_t l4_ip_length = (size_t)ipv4.total_length - ihl_bytes;

    if (ipv4.protocol == 6) {
        decode_tcp_segment(&ipv4, source_ip, destination_ip, l4, l4_available,
                           l4_ip_length, record->original_length, flows,
                           line, line_size);
    } else if (ipv4.protocol == 17) {
        decode_udp_datagram(&ipv4, source_ip, destination_ip, l4, l4_available,
                            l4_ip_length, record->original_length,
                            flows, line, line_size);
    } else {
        (void)snprintf(line, line_size, "IPv4 %s > %s proto=%u",
                       source_ip, destination_ip, (unsigned)ipv4.protocol);
    }
}

void decode_frame(const PcapRecord *record, FlowTable *flows,
                  char *line, size_t line_size)
{
    if (line == NULL || line_size == 0) {
        return;
    }
    line[0] = '\0';
    if (record == NULL || record->data == NULL) {
        (void)snprintf(line, line_size, "malformed Ethernet");
        return;
    }

    EthernetHeader ethernet;
    if (parse_ethernet(record->data, record->captured_length, &ethernet) != PARSE_OK) {
        (void)snprintf(line, line_size, "malformed Ethernet");
        return;
    }
    if (ethernet.ether_type == 0x0806) {
        decode_arp_frame(record->data + 14, record->captured_length - 14,
                         line, line_size);
    } else if (ethernet.ether_type == 0x0800) {
        decode_ipv4_frame(record, flows, line, line_size);
    } else {
        (void)snprintf(line, line_size, "Ethernet type=0x%04x",
                       (unsigned)ethernet.ether_type);
    }
}

static void print_timestamp(FILE *output, uint32_t first_sec, uint32_t first_usec,
                            uint32_t sec, uint32_t usec)
{
    int64_t first = (int64_t)first_sec * 1000000 + first_usec;
    int64_t now = (int64_t)sec * 1000000 + usec;
    int64_t elapsed = now - first;
    if (elapsed < 0) {
        elapsed = 0;
    }
    fprintf(output, "%lld.%06lld",
            (long long)(elapsed / 1000000),
            (long long)(elapsed % 1000000));
}

ReportStatus report_capture(const uint8_t *data, size_t length, FILE *output,
                            FILE *error, bool summary_only)
{
    if (output == NULL || error == NULL) {
        return REPORT_PCAP_ERROR;
    }

    PcapReader reader;
    char pcap_error[160];
    PcapStatus status = pcap_reader_init(&reader, data, length,
                                         pcap_error, sizeof(pcap_error));
    if (status != PCAP_OK) {
        fprintf(error, "%s at frame 0\n", pcap_error);
        return REPORT_PCAP_ERROR;
    }

    FlowTable flows;
    flow_table_init(&flows);

    PcapRecord record;
    uint32_t frame_number = 0;
    uint32_t first_sec = 0;
    uint32_t first_usec = 0;
    bool have_first = false;
    ReportStatus result = REPORT_OK;

    for (;;) {
        status = pcap_reader_next(&reader, &record, pcap_error, sizeof(pcap_error));
        if (status == PCAP_END) {
            break;
        }
        if (status == PCAP_ERROR) {
            fflush(output);
            fprintf(error, "%s at frame %u\n", pcap_error, frame_number + 1u);
            result = REPORT_PCAP_ERROR;
            break;
        }
        ++frame_number;
        if (!have_first) {
            first_sec = record.ts_sec;
            first_usec = record.ts_usec;
            have_first = true;
        }

        char frame_line[256];
        decode_frame(&record, &flows, frame_line, sizeof(frame_line));
        if (!summary_only) {
            fprintf(output, "%u ", frame_number);
            print_timestamp(output, first_sec, first_usec,
                            record.ts_sec, record.ts_usec);
            fprintf(output, " %s\n", frame_line);
        }
    }

    if (result == REPORT_OK && !summary_only && flows.count > 0) {
        fprintf(output, "\n");
    }
    if (result == REPORT_OK) {
        for (size_t i = 0; i < flows.count; ++i) {
            const Flow *flow = &flows.items[i];
            char ip_a[16];
            char ip_b[16];
            format_ipv4(flow->ip_a, ip_a, sizeof(ip_a));
            format_ipv4(flow->ip_b, ip_b, sizeof(ip_b));
            fprintf(output, "%s %s:%u <> %s:%u packets=%u bytes=%llu\n",
                    flow->protocol == 6 ? "TCP" : "UDP",
                    ip_a, (unsigned)flow->port_a,
                    ip_b, (unsigned)flow->port_b,
                    (unsigned)flow->packets,
                    (unsigned long long)flow->bytes);
        }
    }

    flow_table_free(&flows);
    return result;
}

```

### lab.h

```c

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

```

### main.c

```c

#include "lab.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#ifdef TEST
#define main main_exclude
#endif
/**
 * @author Zachary Johnston
 * @date 12-4-2026
 * @brief 
 *  The Command Line Parsing for the Program, and checking whether the provided file can be opened and read from.
 */

static void print_usage(void)
{
    printf("Usage: myapp [-s] <capture>\n"
           "  -s         print only the flow summary\n"
           "  <capture>  a pcap file of Ethernet frames\n");
}

int main(int argc, char **argv)
{
    if (argc == 1) {
        print_usage();
        return 0;
    }

    bool summary_only = false;
    int opt;
    opterr = 0;
    while ((opt = getopt(argc, argv, "s")) != -1) {
        switch (opt) {
        case 's':
            summary_only = true;
            break;
        default:
            print_usage();
            return 1;
        }
    }

    if (optind + 1 != argc) {
        print_usage();
        return 1;
    }

    const char *capture_path = argv[optind];
    FILE *file = fopen(capture_path, "rb");
    if (file == NULL) {
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    long length = ftell(file);
    if (length < 0) {
        fclose(file);
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    rewind(file);
    uint8_t *data = (uint8_t *)malloc(length == 0 ? 1u : (size_t)length);
    if (data == NULL) {
        fclose(file);
        fprintf(stderr, "cannot allocate capture buffer\n");
        return 2;
    }

    size_t read_length = fread(data, 1, (size_t)length, file);
    fclose(file);
    if (read_length != (size_t)length) {
        free(data);
        fprintf(stderr, "cannot read capture file: %s\n", capture_path);
        return 2;
    }

    ReportStatus status = report_capture(data, read_length, stdout, stderr, summary_only);
    free(data);
    return status == REPORT_OK ? 0 : 2;
}

```

## Tests Files
### lab-test.c

```c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "harness/unity.h"
#include "../src/lab.h"

// ANSI Color Formatting Escape Codes
#define RED     "\x1b[31m"
#define GREEN   "\x1b[32m"
#define YELLOW  "\x1b[33m"
#define BLUE    "\x1b[34m"
#define MAGENTA "\x1b[35m"
#define CYAN    "\x1b[36m"

//Bold Color Variants
#define BOLD_RED     "\033[1;31m"
#define BOLD_GREEN   "\033[1;32m"
#define BOLD_YELLOW  "\033[1;33m"
#define BOLD_BLUE    "\033[1;34m"
#define BOLD_MAGENTA "\033[1;35m"
#define BOLD_CYAN    "\033[1;36m"

//Reset Color and Text Attributes
#define RESET   "\x1b[0m"

/* =========================================================================
 * Test Helpers
 * ========================================================================= */

static void write_be16(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)(val >> 8);
    dst[1] = (uint8_t)(val & 0xffu);
}

static void write_be32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val >> 24);
    dst[1] = (uint8_t)((val >> 16) & 0xffu);
    dst[2] = (uint8_t)((val >> 8) & 0xffu);
    dst[3] = (uint8_t)(val & 0xffu);
}

static void write_le32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val & 0xffu);
    dst[1] = (uint8_t)((val >> 8) & 0xffu);
    dst[2] = (uint8_t)((val >> 16) & 0xffu);
    dst[3] = (uint8_t)(val >> 24);
}

static void set_little_pcap_header(uint8_t *data)
{
    memset(data, 0, 24);
    data[0] = 0xd4;
    data[1] = 0xc3;
    data[2] = 0xb2;
    data[3] = 0xa1;
    data[4] = 2;
    data[6] = 4;
    write_le32(data + 16, 65535u);
    write_le32(data + 20, 1u);
}

static void set_big_pcap_header(uint8_t *data)
{
    memset(data, 0, 24);
    data[0] = 0xa1;
    data[1] = 0xb2;
    data[2] = 0xc3;
    data[3] = 0xd4;
    data[4] = 0;
    data[5] = 2;
    data[6] = 0;
    data[7] = 4;
    write_be32(data + 16, 65535u);
    write_be32(data + 20, 1u);
}

static uint16_t compute_transport_checksum(uint32_t src_ip, uint32_t dst_ip,
                                           uint8_t proto, uint16_t len,
                                           const uint8_t *segment, size_t seg_len)
{
    uint8_t *buf = (uint8_t *)malloc(12u + seg_len);
    TEST_ASSERT_NOT_NULL(buf);
    write_be32(buf, src_ip);
    write_be32(buf + 4, dst_ip);
    buf[8] = 0;
    buf[9] = proto;
    write_be16(buf + 10, len);
    memcpy(buf + 12, segment, seg_len);
    uint16_t cksum = internet_checksum(buf, 12u + seg_len);
    free(buf);
    return cksum;
}

static void init_ipv4_packet(uint8_t *ip, uint8_t ihl, uint16_t total_len,
                             uint8_t proto, uint32_t src, uint32_t dst)
{
    memset(ip, 0, (size_t)ihl * 4u);
    ip[0] = (uint8_t)(0x40u | (ihl & 0x0fu));
    write_be16(ip + 2, total_len);
    ip[8] = 64;
    ip[9] = proto;
    write_be32(ip + 12, src);
    write_be32(ip + 16, dst);
    uint16_t cksum = internet_checksum(ip, (size_t)ihl * 4u);
    write_be16(ip + 10, cksum);
}

static size_t build_eth_ipv4_tcp(uint8_t *frame, uint8_t ihl, uint16_t ip_total,
                                 uint32_t src_ip, uint16_t src_port,
                                 uint32_t dst_ip, uint16_t dst_port,
                                 uint8_t tcp_flags, bool valid_cksum)
{
    size_t ihl_bytes = (size_t)ihl * 4u;
    size_t frame_len = 14u + ip_total;
    memset(frame, 0, frame_len);
    write_be16(frame + 12, 0x0800u);
    uint8_t *ip = frame + 14;
    init_ipv4_packet(ip, ihl, ip_total, 6, src_ip, dst_ip);
    uint8_t *tcp = ip + ihl_bytes;
    write_be16(tcp, src_port);
    write_be16(tcp + 2, dst_port);
    write_be32(tcp + 4, 100u);
    write_be32(tcp + 8, 200u);
    tcp[12] = 0x50;
    tcp[13] = tcp_flags;
    write_be16(tcp + 14, 1024u);
    size_t seg_len = (size_t)ip_total - ihl_bytes;
    uint16_t cksum = compute_transport_checksum(src_ip, dst_ip, 6, (uint16_t)seg_len,
                                                tcp, seg_len);
    if (!valid_cksum) {
        cksum ^= 0x0001u;
    }
    write_be16(tcp + 16, cksum);
    return frame_len;
}

static size_t build_eth_ipv4_udp(uint8_t *frame, uint8_t ihl, uint16_t udp_len,
                                 uint32_t src_ip, uint16_t src_port,
                                 uint32_t dst_ip, uint16_t dst_port,
                                 bool zero_cksum, bool valid_cksum)
{
    size_t ihl_bytes = (size_t)ihl * 4u;
    uint16_t ip_total = (uint16_t)(ihl_bytes + udp_len);
    size_t frame_len = 14u + ip_total;
    memset(frame, 0, frame_len);
    write_be16(frame + 12, 0x0800u);
    uint8_t *ip = frame + 14;
    init_ipv4_packet(ip, ihl, ip_total, 17, src_ip, dst_ip);
    uint8_t *udp = ip + ihl_bytes;
    write_be16(udp, src_port);
    write_be16(udp + 2, dst_port);
    write_be16(udp + 4, udp_len);
    if (!zero_cksum) {
        uint16_t cksum = compute_transport_checksum(src_ip, dst_ip, 17, udp_len,
                                                    udp, udp_len);
        if (!valid_cksum) {
            cksum ^= 0x0001u;
        }
        write_be16(udp + 6, cksum);
    }
    return frame_len;
}

void setUp(void) {
    printf(BOLD_RED);
}

void tearDown(void) {}

/* =========================================================================
 * Layer 1 tests: pcap_reader_init and pcap_reader_next
 * ========================================================================= */

static void testPcapLittleAndBigEndianRecords(void)
{
    uint8_t le_buf[24 + 16 + 4];
    set_little_pcap_header(le_buf);
    write_le32(le_buf + 16, 96u);
    write_le32(le_buf + 24, 1000u);
    write_le32(le_buf + 28, 500u);
    write_le32(le_buf + 32, 4u);
    write_le32(le_buf + 36, 4u);
    le_buf[40] = 0xde;
    le_buf[41] = 0xad;
    le_buf[42] = 0xbe;
    le_buf[43] = 0xef;

    PcapReader reader;
    PcapRecord rec;
    char error[128];
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, le_buf, sizeof(le_buf), error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT32(96u, reader.snaplen);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT32(1000u, rec.ts_sec);
    TEST_ASSERT_EQUAL_UINT32(500u, rec.ts_usec);
    TEST_ASSERT_EQUAL_UINT32(4u, rec.captured_length);
    TEST_ASSERT_EQUAL_UINT32(4u, rec.original_length);
    TEST_ASSERT_EQUAL_UINT8(0xde, rec.data[0]);
    TEST_ASSERT_EQUAL(PCAP_END, pcap_reader_next(&reader, &rec, error, sizeof(error)));

    uint8_t be_buf[24 + 16 + 4];
    set_big_pcap_header(be_buf);
    write_be32(be_buf + 24, 2000u);
    write_be32(be_buf + 28, 250u);
    write_be32(be_buf + 32, 4u);
    write_be32(be_buf + 36, 8u);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, be_buf, sizeof(be_buf), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT32(2000u, rec.ts_sec);
    TEST_ASSERT_EQUAL_UINT32(4u, rec.captured_length);
    TEST_ASSERT_EQUAL_UINT32(8u, rec.original_length);
    TEST_ASSERT_EQUAL(PCAP_END, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    printf(BOLD_GREEN);
}

static void testPcapHeaderAndRecordErrors(void)
{
    PcapReader reader;
    PcapRecord rec;
    char error[128];
    uint8_t hdr[24];

    /* NULL reader, NULL data, NULL/zero error buffer */
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(NULL, hdr, sizeof(hdr), NULL, 0));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, NULL, sizeof(hdr), error, 0));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, NULL, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "data"));

    /* Cut off inside file header (7 bytes) */
    uint8_t short_header[7] = {0};
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, short_header, sizeof(short_header), error, sizeof(error)));

    /* pcapng detection */
    uint8_t pcapng[24] = {0x0a, 0x0d, 0x0d, 0x0a};
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, pcapng, sizeof(pcapng), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "pcapng"));

    /* Invalid magic number */
    memset(hdr, 0x55, sizeof(hdr));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "magic"));

    /* Unsupported major version */
    set_little_pcap_header(hdr);
    hdr[4] = 3;
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "version"));

    /* Unsupported link type */
    set_little_pcap_header(hdr);
    hdr[20] = 105;
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "link type"));

    /* Uninitialized / NULL reader / NULL record in pcap_reader_next */
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(NULL, &rec, error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    set_little_pcap_header(hdr);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, NULL, error, sizeof(error)));

    /* Cut off inside record header */
    uint8_t cut_rec_hdr[24 + 10];
    set_little_pcap_header(cut_rec_hdr);
    memset(cut_rec_hdr + 24, 0, 10);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, cut_rec_hdr, sizeof(cut_rec_hdr), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "record header"));

    /* Captured length exceeds original length */
    uint8_t bad_cap[40];
    set_little_pcap_header(bad_cap);
    memset(bad_cap + 24, 0, 16);
    write_le32(bad_cap + 32, 20u);
    write_le32(bad_cap + 36, 10u);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, bad_cap, sizeof(bad_cap), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "exceeds"));

    /* Cut off inside record data */
    uint8_t cut_data[40];
    set_little_pcap_header(cut_data);
    memset(cut_data + 24, 0, 16);
    write_le32(cut_data + 32, 8u);
    write_le32(cut_data + 36, 8u);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, cut_data, sizeof(cut_data), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "record data"));
    printf(BOLD_GREEN);
}

/* =========================================================================
 * Layer 2 tests: parsers, checksums, and formatters
 * ========================================================================= */

static void testEthernetAndArpParsers(void)
{
    uint8_t eth_buf[14] = {0};
    write_be16(eth_buf + 12, 0x0806u);
    EthernetHeader eth;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ethernet(NULL, 14, &eth));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ethernet(eth_buf, 13, &eth));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ethernet(eth_buf, sizeof(eth_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ethernet(eth_buf, sizeof(eth_buf), &eth));
    TEST_ASSERT_EQUAL_UINT16(0x0806u, eth.ether_type);

    uint8_t arp_buf[28] = {0};
    write_be16(arp_buf, 1u);
    write_be16(arp_buf + 2, 0x0800u);
    arp_buf[4] = 6;
    arp_buf[5] = 4;
    write_be16(arp_buf + 6, 1u);
    ArpHeader arp;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_arp(NULL, 28, &arp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_arp(arp_buf, 27, &arp));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_arp(arp_buf, sizeof(arp_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_arp(arp_buf, sizeof(arp_buf), &arp));
    TEST_ASSERT_EQUAL_UINT16(1u, arp.operation);

    uint8_t bad_arp[28];
    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[1] = 2; /* hw type != 1 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));

    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[2] = 0x86; /* proto != 0x0800 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));

    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[4] = 4; /* hlen != 6 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));

    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[5] = 16; /* plen != 4 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));
    printf(BOLD_GREEN);
}

static void testIpv4TcpUdpParsers(void)
{
    uint8_t ip_buf[28];
    init_ipv4_packet(ip_buf, 6, 28, 6, 0x0a000001u, 0x0a000002u);
    IPv4Header ipv4;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ipv4(NULL, 20, &ipv4));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ipv4(ip_buf, 19, &ipv4));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ipv4(ip_buf, 20, &ipv4)); /* IHL=6 > 20 bytes */
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ipv4(ip_buf, sizeof(ip_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ipv4(ip_buf, sizeof(ip_buf), &ipv4));
    TEST_ASSERT_EQUAL_UINT8(6u, ipv4.header_length);
    TEST_ASSERT_EQUAL_UINT8(6u, ipv4.protocol);

    uint8_t bad_ip[24];
    memcpy(bad_ip, ip_buf, sizeof(bad_ip));
    bad_ip[0] = 0x65; /* version 6 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));

    memcpy(bad_ip, ip_buf, sizeof(bad_ip));
    bad_ip[0] = 0x44; /* IHL < 5 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));

    init_ipv4_packet(bad_ip, 5, 19, 6, 0x0a000001u, 0x0a000002u); /* total < header */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));

    init_ipv4_packet(bad_ip, 5, 60, 6, 0x0a000001u, 0x0a000002u); /* total > length */
    TEST_ASSERT_EQUAL(PARSE_TRUNCATED, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));
    TEST_ASSERT_EQUAL_UINT16(60u, ipv4.total_length);

    /* TCP parser */
    uint8_t tcp_buf[24] = {0};
    write_be16(tcp_buf, 5000u);
    write_be16(tcp_buf + 2, 80u);
    tcp_buf[12] = 0x60; /* data_offset = 6 (24 bytes) */
    tcp_buf[13] = 0x12;
    write_be16(tcp_buf + 14, 1024u);
    TCPHeader tcp;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_tcp(NULL, 20, &tcp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_tcp(tcp_buf, 19, &tcp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_tcp(tcp_buf, 20, &tcp)); /* 24 > 20 */
    TEST_ASSERT_EQUAL(PARSE_OK, parse_tcp(tcp_buf, sizeof(tcp_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_tcp(tcp_buf, sizeof(tcp_buf), &tcp));
    TEST_ASSERT_EQUAL_UINT16(5000u, tcp.source_port);
    TEST_ASSERT_EQUAL_UINT16(80u, tcp.destination_port);
    TEST_ASSERT_EQUAL_UINT8(6u, tcp.header_length);

    uint8_t bad_tcp[20] = {0};
    bad_tcp[12] = 0x40; /* data_offset < 5 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_tcp(bad_tcp, sizeof(bad_tcp), &tcp));

    /* UDP parser */
    uint8_t udp_buf[8] = {0x13, 0x88, 0, 80, 0, 8, 0, 0};
    UDPHeader udp;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_udp(NULL, 8, &udp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_udp(udp_buf, 7, &udp));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_udp(udp_buf, sizeof(udp_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_udp(udp_buf, sizeof(udp_buf), &udp));
    TEST_ASSERT_EQUAL_UINT16(8u, udp.length);

    uint8_t bad_udp[8] = {0, 0, 0, 0, 0, 7, 0, 0};
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_udp(bad_udp, sizeof(bad_udp), &udp));
    printf(BOLD_GREEN);
}

static void testChecksumsAndFormatters(void)
{
    /* Empty / NULL */
    TEST_ASSERT_EQUAL_UINT16(0xffffu, internet_checksum(NULL, 0));
    TEST_ASSERT_FALSE(internet_checksum_valid(NULL, 0));

    /* Odd length */
    const uint8_t odd[] = {0x00, 0x01, 0x00, 0x02, 0x05};
    TEST_ASSERT_EQUAL_UINT16(0xfafcu, internet_checksum(odd, sizeof(odd)));

    /* Multi-carry: 0xffff + 0xffff + 0x0001 = 0x1ffff -> 0x10000 -> 0x0001 */
    const uint8_t multi_carry[] = {0xff, 0xff, 0xff, 0xff, 0x00, 0x01};
    TEST_ASSERT_EQUAL_UINT16(0xfffeu, internet_checksum(multi_carry, sizeof(multi_carry)));

    /* Valid and invalid checksum verification */
    uint8_t valid_odd[5] = {0x12, 0x34, 0x00, 0x00, 0x56};
    uint16_t cksum = internet_checksum(valid_odd, sizeof(valid_odd));
    write_be16(valid_odd + 2, cksum);
    TEST_ASSERT_TRUE(internet_checksum_valid(valid_odd, sizeof(valid_odd)));
    valid_odd[4] ^= 0x01u;
    TEST_ASSERT_FALSE(internet_checksum_valid(valid_odd, sizeof(valid_odd)));

    /* format_ipv4 */
    char ip[16];
    format_ipv4(0x08080808u, NULL, sizeof(ip));
    format_ipv4(0x08080808u, ip, 0);
    format_ipv4(0x08080808u, ip, sizeof(ip));
    TEST_ASSERT_EQUAL_STRING("8.8.8.8", ip);

    /* format_mac */
    const uint8_t mac[6] = {0x00, 0x22, 0x5f, 0x4d, 0x5e, 0x6f};
    char mac_str[18];
    format_mac(NULL, mac_str, sizeof(mac_str));
    format_mac(mac, NULL, sizeof(mac_str));
    format_mac(mac, mac_str, 0);
    format_mac(mac, mac_str, sizeof(mac_str));
    TEST_ASSERT_EQUAL_STRING("00:22:5f:4d:5e:6f", mac_str);

    /* format_tcp_flags */
    char flags[16];
    format_tcp_flags(0x12u, NULL, sizeof(flags));
    format_tcp_flags(0x12u, flags, 0);
    format_tcp_flags(0u, flags, sizeof(flags));
    TEST_ASSERT_EQUAL_STRING("none", flags);
    format_tcp_flags(0x12u, flags, sizeof(flags));
    TEST_ASSERT_EQUAL_STRING("S.", flags);
    format_tcp_flags(0xffu, flags, sizeof(flags));
    TEST_ASSERT_EQUAL_STRING("FSRPUEW.", flags);
    printf(BOLD_GREEN);
}

/* =========================================================================
 * Layer 3 tests: flow_table_*, decode_frame, and report_capture
 * ========================================================================= */

static void testFlowTableOperations(void)
{
    flow_table_init(NULL);
    flow_table_free(NULL);
    TEST_ASSERT_NULL(flow_table_record(NULL, 6, 1, 10, 2, 20, 50));

    FlowTable table;
    flow_table_init(&table);

    /* Bidirectional merge keeps side A as first packet's source */
    Flow *f1 = flow_table_record(&table, 6, 0x0a000001u, 5000, 0x0a000002u, 80, 60);
    TEST_ASSERT_NOT_NULL(f1);
    Flow *f2 = flow_table_record(&table, 6, 0x0a000002u, 80, 0x0a000001u, 5000, 74);
    TEST_ASSERT_EQUAL_PTR(f1, f2);
    TEST_ASSERT_EQUAL_UINT32(2u, f1->packets);
    TEST_ASSERT_EQUAL_UINT64(134u, f1->bytes);
    TEST_ASSERT_EQUAL_UINT32(0x0a000001u, f1->ip_a);

    /* Same endpoints over UDP creates a distinct flow */
    Flow *u1 = flow_table_record(&table, 17, 0x0a000001u, 5000, 0x0a000002u, 80, 50);
    TEST_ASSERT_NOT_EQUAL(f1, u1);

    /* Endpoint mismatches on forward and reverse directions create distinct flows */
    Flow *f3 = flow_table_record(&table, 6, 0x0a000002u, 81, 0x0a000001u, 5000, 54);
    TEST_ASSERT_NOT_EQUAL(f1, f3);
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000001u, 5001, 0x0a000002u, 80, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000001u, 5000, 0x0a000003u, 80, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000001u, 5000, 0x0a000002u, 81, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000002u, 80, 0x0a000003u, 5000, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000002u, 80, 0x0a000001u, 5001, 54));

    /* Grow past initial capacity of 8 */
    for (uint16_t p = 1000; p < 1010; ++p) {
        TEST_ASSERT_NOT_NULL(flow_table_record(&table, 6, 0x0a000001u, p, 0x0a000002u, 443, 60));
    }
    TEST_ASSERT_TRUE(table.count > 8u);

    flow_table_free(&table);
    TEST_ASSERT_NULL(table.items);
    TEST_ASSERT_EQUAL_UINT(0u, table.count);
    printf(BOLD_GREEN);
}

static void testDecodeFrameAllMalformedAndProtocols(void)
{
    char line[256];
    uint8_t buf[128];
    PcapRecord rec = {0};

    /* Defensive guards */
    decode_frame(&rec, NULL, NULL, sizeof(line));
    decode_frame(&rec, NULL, line, 0);
    decode_frame(NULL, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed Ethernet", line);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed Ethernet", line);

    /* Short Ethernet */
    memset(buf, 0, sizeof(buf));
    rec.data = buf;
    rec.captured_length = 13;
    rec.original_length = 13;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed Ethernet", line);

    /* Unknown EtherType */
    write_be16(buf + 12, 0x86ddu);
    rec.captured_length = 14;
    rec.original_length = 14;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("Ethernet type=0x86dd", line);

    /* Malformed ARP (< 28 bytes) */
    write_be16(buf + 12, 0x0806u);
    rec.captured_length = 41;
    rec.original_length = 41;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed ARP", line);

    /* ARP request (op=1), reply (op=2), and other op (op=3) */
    uint8_t *arp = buf + 14;
    memset(arp, 0, 28);
    write_be16(arp, 1u);
    write_be16(arp + 2, 0x0800u);
    arp[4] = 6;
    arp[5] = 4;
    write_be16(arp + 6, 1u);
    arp[8] = 0xaa; arp[9] = 0xbb; arp[10] = 0xcc; arp[11] = 0xdd; arp[12] = 0xee; arp[13] = 0xff;
    write_be32(arp + 14, 0x0a000001u);
    write_be32(arp + 24, 0x0a000002u);
    rec.captured_length = 42;
    rec.original_length = 42;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("ARP request who-has 10.0.0.2 tell 10.0.0.1", line);

    write_be16(arp + 6, 2u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("ARP reply 10.0.0.1 is-at aa:bb:cc:dd:ee:ff", line);

    write_be16(arp + 6, 3u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("ARP op=3", line);

    /* Malformed IPv4 (< 20 bytes and total_length > captured without snaplen) */
    write_be16(buf + 12, 0x0800u);
    rec.captured_length = 33;
    rec.original_length = 33;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed IPv4", line);

    init_ipv4_packet(buf + 14, 5, 60, 17, 0x0a000001u, 0x0a000002u);
    rec.captured_length = 42;
    rec.original_length = 42;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed IPv4", line);

    /* IPv4 bad-header-cksum */
    init_ipv4_packet(buf + 14, 5, 28, 17, 0x0a000001u, 0x0a000002u);
    buf[14 + 10] ^= 0x01u;
    rec.captured_length = 42;
    rec.original_length = 42;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("IPv4 10.0.0.1 > 10.0.0.2 proto=17 bad-header-cksum", line);

    /* IPv4 fragment (MF and offset) */
    init_ipv4_packet(buf + 14, 5, 28, 17, 0x0a000001u, 0x0a000002u);
    write_be16(buf + 14 + 6, 0x2000u);
    write_be16(buf + 14 + 10, 0u);
    write_be16(buf + 14 + 10, internet_checksum(buf + 14, 20));
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("IPv4 10.0.0.1 > 10.0.0.2 proto=17 fragment", line);

    /* IPv4 unknown protocol */
    init_ipv4_packet(buf + 14, 5, 28, 47, 0x0a000001u, 0x0a000002u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("IPv4 10.0.0.1 > 10.0.0.2 proto=47", line);

    /* Malformed TCP (< 20 bytes) */
    init_ipv4_packet(buf + 14, 5, 28, 6, 0x0a000001u, 0x0a000002u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed TCP", line);

    /* TCP with IPv4 options (IHL=6), Ethernet padding (60B wire), cksum=ok */
    size_t tcp_len = build_eth_ipv4_tcp(buf, 6, 44, 0x0a000001u, 5000, 0x0a000002u, 80, 0x02, true);
    memset(buf + tcp_len, 0xaa, 60u - tcp_len);
    rec.captured_length = 60u;
    rec.original_length = 60u;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("TCP 10.0.0.1:5000 > 10.0.0.2:80 [S] seq=100 ack=200 win=1024 len=0 cksum=ok", line);

    /* TCP snaplen-truncated (partial) */
    tcp_len = build_eth_ipv4_tcp(buf, 5, 60, 0x0a000001u, 5000, 0x0a000002u, 80, 0x18, true);
    rec.captured_length = (uint32_t)(tcp_len - 5u);
    rec.original_length = (uint32_t)tcp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("TCP 10.0.0.1:5000 > 10.0.0.2:80 [P.] seq=100 ack=200 win=1024 len=20 cksum=partial", line);

    /* Malformed UDP: length > ipv4 payload, length > captured without snaplen */
    size_t udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, true, true);
    write_be16(buf + 14 + 20 + 4, 20u); /* udp length 20 > ipv4 payload 13 */
    rec.captured_length = (uint32_t)udp_len;
    rec.original_length = (uint32_t)udp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed UDP", line);

    /* UDP length > available without snaplen (truncated by IP total_length vs captured? e.g. parse_udp < 8) */
    init_ipv4_packet(buf + 14, 5, 24, 17, 0x0a000001u, 0x0a000002u);
    rec.captured_length = 38;
    rec.original_length = 38;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed UDP", line);

    /* UDP length > udp_available when !snap_truncated via IPv4 header + shorter capture impossible unless parse_udp ok;
       test udp_length <= l4_ip_length with snap_truncated=false covered, now test snap_truncated UDP partial + bad + ok + none */
    udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, true, true);
    rec.captured_length = (uint32_t)udp_len;
    rec.original_length = (uint32_t)udp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=none", line);

    udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, false, true);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=ok", line);

    udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, false, false);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=bad", line);

    rec.captured_length = (uint32_t)(udp_len - 2u);
    rec.original_length = (uint32_t)udp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=partial", line);
    printf(BOLD_GREEN);
}

static void testReportCaptureModesAndErrors(void)
{
    FILE *out = tmpfile();
    FILE *err = tmpfile();
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_NOT_NULL(err);

    /* NULL streams */
    uint8_t hdr[24];
    set_little_pcap_header(hdr);
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR, report_capture(hdr, sizeof(hdr), NULL, err, false));
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR, report_capture(hdr, sizeof(hdr), out, NULL, false));

    /* Frame 0 pcap error */
    uint8_t bad_hdr[7] = {0};
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR, report_capture(bad_hdr, sizeof(bad_hdr), out, err, false));

    /* Empty capture (0 frames) */
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(hdr, sizeof(hdr), out, err, false));

    /* Capture with 0 flows (ARP only) */
    uint8_t arp_cap[24 + 16 + 42];
    memset(arp_cap, 0, sizeof(arp_cap));
    set_little_pcap_header(arp_cap);
    write_le32(arp_cap + 32, 42u);
    write_le32(arp_cap + 36, 42u);
    write_be16(arp_cap + 40 + 12, 0x0806u);
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(arp_cap, sizeof(arp_cap), out, err, false));

    /* Capture with TCP + UDP bidirectional flows and backward timestamp clamping */
    uint8_t tcp1[54], tcp2[54], udp1[42];
    size_t l_tcp1 = build_eth_ipv4_tcp(tcp1, 5, 40, 0x0a000001u, 5000, 0x0a000002u, 80, 0x02, true);
    size_t l_tcp2 = build_eth_ipv4_tcp(tcp2, 5, 40, 0x0a000002u, 80, 0x0a000001u, 5000, 0x12, false);
    size_t l_udp1 = build_eth_ipv4_udp(udp1, 5, 8, 0x0a000001u, 5353, 0x0a000002u, 53, false, true);

    uint8_t cap[24 + 16 + 54 + 16 + 54 + 16 + 42];
    set_little_pcap_header(cap);
    size_t off = 24;
    const uint8_t *frames[3] = {tcp1, tcp2, udp1};
    size_t lens[3] = {l_tcp1, l_tcp2, l_udp1};
    uint32_t secs[3] = {100u, 99u, 101u};
    for (size_t i = 0; i < 3; ++i) {
        write_le32(cap + off, secs[i]);
        write_le32(cap + off + 4, 0u);
        write_le32(cap + off + 8, (uint32_t)lens[i]);
        write_le32(cap + off + 12, (uint32_t)lens[i]);
        memcpy(cap + off + 16, frames[i], lens[i]);
        off += 16 + lens[i];
    }

    FILE *full_out = tmpfile();
    TEST_ASSERT_NOT_NULL(full_out);
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(cap, sizeof(cap), full_out, err, false));
    rewind(full_out);
    char text[1024];
    size_t n = fread(text, 1, sizeof(text) - 1, full_out);
    text[n] = '\0';
    fclose(full_out);
    TEST_ASSERT_NOT_NULL(strstr(text, "1 0.000000 TCP 10.0.0.1:5000 > 10.0.0.2:80 [S]"));
    TEST_ASSERT_NOT_NULL(strstr(text, "2 0.000000 TCP 10.0.0.2:80 > 10.0.0.1:5000 [S.]"));
    TEST_ASSERT_NOT_NULL(strstr(text, "cksum=bad"));
    TEST_ASSERT_NOT_NULL(strstr(text, "\n\nTCP 10.0.0.1:5000 <> 10.0.0.2:80 packets=2 bytes=108\n"));
    TEST_ASSERT_NOT_NULL(strstr(text, "UDP 10.0.0.1:5353 <> 10.0.0.2:53 packets=1 bytes=42\n"));

    /* Summary-only mode (-s): no frame lines and no blank line */
    FILE *sum_out = tmpfile();
    TEST_ASSERT_NOT_NULL(sum_out);
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(cap, sizeof(cap), sum_out, err, true));
    rewind(sum_out);
    n = fread(text, 1, sizeof(text) - 1, sum_out);
    text[n] = '\0';
    fclose(sum_out);
    TEST_ASSERT_EQUAL_STRING("TCP 10.0.0.1:5000 <> 10.0.0.2:80 packets=2 bytes=108\n"
                             "UDP 10.0.0.1:5353 <> 10.0.0.2:53 packets=1 bytes=42\n",
                             text);

    /* Truncated mid-capture after frame 1 -> error at frame 2, summary skipped */
    FILE *trunc_out = tmpfile();
    FILE *trunc_err = tmpfile();
    TEST_ASSERT_NOT_NULL(trunc_out);
    TEST_ASSERT_NOT_NULL(trunc_err);
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR,
                      report_capture(cap, 24u + 16u + l_tcp1 + 8u, trunc_out, trunc_err, false));
    rewind(trunc_err);
    n = fread(text, 1, sizeof(text) - 1, trunc_err);
    text[n] = '\0';
    TEST_ASSERT_NOT_NULL(strstr(text, "at frame 2"));
    fclose(trunc_out);
    fclose(trunc_err);

    fclose(out);
    fclose(err);
    printf(BOLD_GREEN);
}

int main(void)
{
    UNITY_BEGIN();
    printf(BOLD_BLUE "------------------------------------------\n" RESET);
    printf(BOLD_BLUE "P4 Wireshark Pcap Packet Processing Tests:\n" RESET);
    printf(BOLD_BLUE "------------------------------------------\n" RESET);
    RUN_TEST(testPcapLittleAndBigEndianRecords);
    printf(RESET);
    RUN_TEST(testPcapHeaderAndRecordErrors);
    printf(RESET);
    RUN_TEST(testEthernetAndArpParsers);
    printf(RESET);
    RUN_TEST(testIpv4TcpUdpParsers);
    printf(RESET);
    RUN_TEST(testChecksumsAndFormatters);
    printf(RESET);
    RUN_TEST(testFlowTableOperations);
    printf(RESET);
    RUN_TEST(testDecodeFrameAllMalformedAndProtocols);
    printf(RESET);
    RUN_TEST(testReportCaptureModesAndErrors);
    printf(RESET);
    return UNITY_END();
}

```

## Scripts Files
Report generated on 12/05/2026 at 07:43:18


---

## End of Report

SHA-256 Hash of the report: b0897df6ae5d9ae4912ca2f7ae54e8155b480285f247660bd3c5b51ab781d588

Do not edit the generated report. Any changes will be reported as academic dishonesty

---
## GitHub Info
- GitHub repo name: ZachCJ/cs425-p4
- The repository visibility is public.
- The workflow was triggered by ZachCJ
