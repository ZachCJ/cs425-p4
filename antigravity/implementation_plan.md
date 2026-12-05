# Implementation Plan: Improve `src/*` Modularity, Parsing, and `tests/*` Coverage

## Goal Description
Address every code, architecture, and test coverage weakness identified in [geminiHydrogenReview.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenReview.md) to maximize compliance with [Assignment.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/Assignment.md) and its 100-point rubric. Specifically:
1. Update [src/main.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/main.c) to use `getopt` as required by Task 1.
2. Refactor [src/lab.h](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.h) and [src/lab.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.c) to fully realize the three-layer architecture (exposing `FlowTable` and `decode_frame`), eliminate raw-byte re-parsing and unreachable/dead branches, deduplicate checksum math, and add missing null/bounds guards and docstrings.
3. Expand [tests/lab-test.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/tests/lab-test.c) to test **every** function declared in `src/lab.h` (including `format_mac`, `flow_table_*`, and `decode_frame`) and achieve **100% line and branch coverage** across `src/lab.c` (excluding only unreachable OOM system/library branches if any).
4. Complete [README.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/README.md) (`Known Bugs or Issues`, `Design` -> `The Three Layers`, and `Wireshark` flow table + answers to the 4 capture questions), while leaving `## Experience` untouched for the user to fill out.
5. Leave [geminiHydrogenReview.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenReview.md) untouched and maintain a log of prompts, reasoning, changes, verification outputs, and telemetry in [geminiHydrogenChanges.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenChanges.md).

---

## User Review Required

> [!IMPORTANT]
> **Layer 3 API Additions in `src/lab.h`**
> To satisfy Task 2 ("a function that walks one frame down the stack using the parsers and produces its line, a flow table, and a function that runs a whole capture and writes the report to a `FILE *`"), this plan promotes `Flow`, `FlowTable`, `flow_table_*`, and `decode_frame` into `src/lab.h` and decomposes `report_capture`. Existing signatures (`pcap_reader_*`, `parse_*`, `internet_checksum*`, `format_*`, `report_capture`) remain intact.

> [!NOTE]
> **`parse_ipv4` Truncation Semantics**
> `parse_ipv4` currently returns `PARSE_TRUNCATED` both when the IPv4 header itself (`ihl * 4`) exceeds `length` and when `total_length > length`, forcing `report_capture` to re-parse raw `ip[]` bytes. Changing `ihl * 4 > length` to return `PARSE_TOO_SHORT` (header does not fit) while keeping `total_length > length` as `PARSE_TRUNCATED` (after populating `*header`) removes all raw-byte re-parsing in Layer 3.

> [!NOTE]
> **Wireshark GUI Column in `README.md`**
> Because Wireshark GUI is not installed/runnable in this environment, the Wireshark comparison table in [README.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/README.md) will list `myapp`'s observed packet/byte counts alongside the expected packet/wire-byte totals from `day-in-the-life.pcap`, and note that you should confirm the Wireshark Conversations UI numbers on your machine (and complete `## Experience`).

---

## Proposed Changes

### CLI Entry Point (`src/main.c`)

#### [MODIFY] [main.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/main.c)
- Replace the manual `for`/`strcmp` loop with `<unistd.h>` `getopt(argc, argv, "s")` (verified supported in both Linux GCC and local MinGW GCC).
- Keep exact exit codes:
  - `argc == 1`: print usage message and return `0`.
  - Unknown option (`?`) or `optind + 1 != argc`: print usage message and return `1`.
  - Valid `<capture>`: read file into memory, call `report_capture`, return `0` on `REPORT_OK` or `2` on I/O or pcap errors.
- Update `print_usage()` to print the full usage message from `Assignment.md`:
  ```c
  static void print_usage(void)
  {
      printf("Usage: myapp [-s] <capture>\n"
             "  -s         print only the flow summary\n"
             "  <capture>  a pcap file of Ethernet frames\n");
  }
  ```

---

### Core Header & Three-Layer Implementation (`src/lab.h`, `src/lab.c`)

#### [MODIFY] [lab.h](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.h)
- Organize declarations explicitly under the three Task 2 layers with concise Doxygen comments:
  - **Layer 1 (In-memory pcap reader):** `PcapStatus`, `PcapReader`, `PcapRecord`, `pcap_reader_init`, `pcap_reader_next`.
  - **Layer 2 (Header parsers, checksums, formatters):** `ParseStatus`, `EthernetHeader`, `ArpHeader`, `IPv4Header`, `TCPHeader`, `UDPHeader`, `parse_ethernet`, `parse_arp`, `parse_ipv4`, `parse_tcp`, `parse_udp`, `internet_checksum`, `internet_checksum_valid`, `format_ipv4`, `format_mac`, `format_tcp_flags`.
  - **Layer 3 (Decoding, flow table, reporting):** Add `Flow`, `FlowTable`, `flow_table_init`, `flow_table_free`, `flow_table_record`, and `decode_frame`, alongside `ReportStatus` and `report_capture`:
    ```c
    typedef struct {
        uint8_t protocol;
        uint32_t ip_a;
        uint16_t port_a;
        uint32_t ip_b;
        uint16_t port_b;
        uint32_t packets;
        uint64_t bytes;
    } Flow;

    typedef struct {
        Flow *items;
        size_t count;
        size_t capacity;
    } FlowTable;

    void flow_table_init(FlowTable *table);
    void flow_table_free(FlowTable *table);
    Flow *flow_table_record(FlowTable *table, uint8_t protocol,
                            uint32_t src_ip, uint16_t src_port,
                            uint32_t dst_ip, uint16_t dst_port,
                            uint32_t original_length);
    void decode_frame(const PcapRecord *record, FlowTable *flows,
                      char *line, size_t line_size);
    ```

#### [MODIFY] [lab.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.c)
- **Layer 1 fixes:**
  - Add `if (reader == NULL || data == NULL)` check in `pcap_reader_init` before reading `data[0]`.
- **Layer 2 fixes & deduplication:**
  - In `parse_ipv4`, return `PARSE_TOO_SHORT` when `header_bytes > length` (header does not fit) and `PARSE_TRUNCATED` only when `total_length > length` (after populating `*header`).
  - Add `if (output == NULL || output_size == 0) return;` guard to `format_tcp_flags`.
  - Extract shared `checksum_add_bytes(uint32_t sum, const uint8_t *data, size_t length)` and `checksum_fold(uint32_t sum)` helpers so `internet_checksum`, `internet_checksum_valid`, and `pseudo_checksum_sum` share one implementation.
- **Layer 3 refactoring & dead-code removal:**
  - Remove dead `endpoint_before()` and the redundant `if/else` in `find_or_add_flow`; implement `flow_table_init`, `flow_table_free`, and `flow_table_record` (guarding `realloc == NULL` with `GCOVR_EXCL_START/STOP` only if OOM cannot be triggered cleanly without a failing allocator).
  - Implement `decode_frame` using small, focused static helpers (`decode_arp_frame`, `decode_ipv4_frame`, `decode_tcp_segment`, `decode_udp_datagram`), eliminating the raw IPv4 re-parsing block (`src/lab.c:533-555`) and unreachable `ihl_bytes > ip_available` checks (`src/lab.c:573-574`, `632-633`).
  - Refine transport `partial` check to `available < segment_length` (plus ensuring `snap_truncated` frames whose IP payload was cut report `partial`, while not falsely flagging frames where only Ethernet padding was cut).
  - In `report_capture`, call `fflush(output)` before printing errors to `error` on `PCAP_ERROR`, ensuring ordered frame output before diagnostics.

```mermaid
flowchart LR
    main["src/main.c (getopt + file read)"] --> L3["Layer 3: report_capture"]
    L3 --> L1["Layer 1: pcap_reader_init / next"]
    L3 --> DF["Layer 3: decode_frame + FlowTable"]
    DF --> L2["Layer 2: parse_* / checksum / format_*"]
```

---

### Comprehensive Unit Test Suite (`tests/lab-test.c`)

#### [MODIFY] [lab-test.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/tests/lab-test.c)
Organize tests cleanly by layer and cover **every** function in `src/lab.h` and **every** Task 3 scenario:
1. **Layer 1 tests (`pcap_reader_init`, `pcap_reader_next`):**
   - Little-endian and big-endian valid headers + reading valid records via `pcap_reader_next`.
   - Cut off inside file header (`7` bytes), pcapng (`0a 0d 0d 0a`), invalid magic, unsupported major version (`!= 2`), non-Ethernet link type (`!= 1`), `NULL` reader / `NULL` data, `error == NULL` / `error_size == 0`.
   - Uninitialized reader / `NULL` record, `PCAP_END`, cut off inside record header (`< 16` remaining), cut off inside record data, `captured_length > original_length`.
2. **Layer 2 tests (`parse_*`, checksums, formatters):**
   - `parse_ethernet`: `< 14` bytes, `NULL` data, `NULL` header, `0x0806`, `0x0800`, `0x86dd`.
   - `parse_arp`: `< 28` bytes, `NULL` data, each illegal field (`hw != 1`, `proto != 0x0800`, `hlen != 6`, `plen != 4`), valid request/reply.
   - `parse_ipv4`: `< 20` bytes, `NULL` data, `version != 4`, `ihl < 5`, `ihl * 4 > length`, `total_length < header_bytes`, `total_length > length` (`PARSE_TRUNCATED` with populated struct), valid options (`IHL = 6`).
   - `parse_tcp`: `< 20` bytes, `NULL` data, `data_offset < 5`, `data_offset * 4 > length`, valid header + options.
   - `parse_udp`: `< 8` bytes, `NULL` data, `udp_length < 8`, valid header.
   - `internet_checksum` / `internet_checksum_valid`: empty (`0` bytes), odd byte count, single carry, **multi-carry** (`{0xff, 0xff, 0xff, 0xff, 0xff, 0xff}`), valid vs invalid checksums.
   - `format_ipv4`, **`format_mac`** (currently 0% covered), `format_tcp_flags` (`none`, `S.`, all `FSRPUEW.` flags, NULL/0-size guards).
3. **Layer 3 tests (`flow_table_*`, `decode_frame`, `report_capture`):**
   - `flow_table_init`, `flow_table_record` (reverse direction merge, distinct protocols, capacity growth > 8 flows), `flow_table_free`.
   - `decode_frame`: every Task 1 malformed line (`malformed Ethernet`, `malformed ARP`, `malformed IPv4` across all conditions, `malformed TCP`, `malformed UDP` including `udp_length > ipv4_payload` and `udp_length > captured` non-snaplen), `Ethernet type=0x...`, `ARP request`, `ARP reply`, `ARP op=...`, `IPv4 ... bad-header-cksum`, `IPv4 ... fragment` (MF and offset), `IPv4 ... proto=...`, IPv4 with options (`IHL=6`) + TCP/UDP offset check, Ethernet padding ignored, snaplen-truncated TCP & UDP (`cksum=partial`), UDP `cksum=none` / `ok` / `bad`, TCP `cksum=ok` / `bad`, negative timestamp delta clamping.
   - `report_capture`: full output vs `-s` (`summary_only = true`), empty capture (0 records), pcap error at frame 0 and frame > 0 (verifying `stderr` message and omitted summary).

---

### Documentation (`README.md`)

#### [MODIFY] [README.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/README.md)
- Keep student header (`Zachary Johnston`, email, `CS425-001`) and leave `## Experience` untouched with its `TODO` prompt for the user.
- Update `## Known Bugs or Issues` (state no known parser/memory issues after fixes, or note any environment caveats).
- Complete `## Design` -> `### The Three Layers`:
  - **1. The pcap reader:** `PcapReader`, `PcapRecord`, `pcap_reader_init`, `pcap_reader_next`, byte-order detection, shift-based decoding, bounds checks.
  - **2. The header parsers:** `parse_ethernet`, `parse_arp`, `parse_ipv4`, `parse_tcp`, `parse_udp`, `internet_checksum*`, `format_*`, length-bounded and allocation/I/O-free.
  - **3. Decoding and Reporting:** `FlowTable`, `decode_frame`, `report_capture`, `main.c` (`getopt` + file read).
- Complete `### Wireshark` using observed `day-in-the-life.pcap` and `snaplen.pcap` data:
  1. Flow summary table covering all 5 flows (`UDP 0.0.0.0:68 <> 255.255.255.255:67`, `UDP 68.85.2.1:67 <> 255.255.255.255:68`, `UDP 68.85.2.101:51334 <> 68.87.71.226:53`, `TCP 68.85.2.101:49152 <> 64.233.169.105:80`, `UDP 68.85.2.101:41337 <> 64.233.169.105:33434`).
  2. Note any discrepancies checked (frame 15 in `snaplen.pcap` has captured length `96` vs original wire length `1514`).
  3. Concise answers grounded in `day-in-the-life.pcap` frame inspection:
     - **DHCP `0.0.0.0` -> `255.255.255.255` (frames 1, 3):** Host has no leased IP yet (`0.0.0.0`) and broadcasts (`255.255.255.255`) to reach any local DHCP server.
     - **ARP request 42 B vs reply 60 B (frames 6, 7):** Capture was taken on the sending laptop; outgoing frame 6 is captured pre-NIC before 60-byte Ethernet minimum padding, while incoming frame 7 arrives already padded by the sender/NIC to 60 bytes.
     - **Bad checksum & TCP recovery (frames 15–19):** Frame 15 (`seq=2215467234`, `len=1460`) has `cksum=bad`; frame 16 arrives out-of-order (`seq=2215468694`), frame 17 sends a duplicate ACK (`ack=2215467234`), and frame 18 retransmits the 1460-byte segment with `cksum=ok`, acknowledged in frame 19 (`ack=2215469350`).
     - **Frame 24:** ICMP Time Exceeded (`type=11, code=0`) sent by router `68.85.2.1` because frame 23 (traceroute UDP probe) arrived with `TTL=1`, expiring at the first hop.
- Remove the unused `## Analysis` / `example_plot.png` template placeholder since the assignment does not ask for an Analysis plot.

---

### Change & Telemetry Log (`geminiHydrogenChanges.md`)

#### [NEW] [geminiHydrogenChanges.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenChanges.md)
- Keep [geminiHydrogenReview.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenReview.md) completely unmodified.
- Log all prompts in this continuation, architectural/debugging reasoning, exact file modifications, verification results (tests, capture diffs, coverage numbers), and observable context/telemetry summary.

---

## Verification Plan

### Automated Tests
1. **Clean build & release warnings check:**
   - Build release, debug, test, and debug-test targets with `gcc` using the exact flags in [Makefile](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/Makefile) (`make all` or equivalent `gcc` invocations if Windows `make`/MinGW path quoting requires running `gcc` directly, ensuring zero warnings).
2. **Unit tests:**
   - Run `./build/tests/myapp_t.exe` and verify all Unity tests pass with 0 failures.
3. **Line & Branch Coverage:**
   - Run `gcov -n -b build/tests/lab.c.gcno` (and inspect any `#####` lines with `gcov -t -b`) to confirm **100% line coverage** and full branch execution on `src/lab.c`.
4. **Capture Regression & CLI Tests:**
   - Diff `./build/release/myapp.exe p4-captures/malformed.pcap` against `p4-captures/malformed.txt` (must match identically).
   - Run `./build/release/myapp.exe` on `day-in-the-life.pcap`, `day-in-the-life-be.pcap`, `snaplen.pcap`, and `truncated.pcap` (verifying `truncated.pcap` exits `2` and prints frame 13 error to `stderr`).
   - Verify CLI exit codes: no args (`0`), `-s` (`0`), invalid flag (`1`), missing file (`2`).

### Manual Verification
- On Linux/Codespaces or GitHub Actions CI: run `make clean && make all && make check && make report && make leak && make leak-test` to verify AddressSanitizer (`detect_leaks=1`) and `gcovr` 100% coverage in the Linux grading environment.
