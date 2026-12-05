# CS425 P4 Code & Test Review — Gemini 4 Hydrogen

**Repository:** `cs425-p4`  
**Date:** 2026-12-04  
**Reviewer Model:** Gemini 4 Hydrogen (High)  
**Reviewed Files:**
- [Assignment.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/Assignment.md)
- [src/lab.h](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.h)
- [src/lab.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.c)
- [src/main.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/main.c)
- [tests/lab-test.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/tests/lab-test.c)
- [README.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/README.md)
- [Makefile](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/Makefile)

---

## 1. Executive Summary & Overall Rating

**Overall Score Estimate:** **~75.5 / 100 (Functional Core Complete; Testing, Modularity Polish, and Documentation Incomplete)**

The core packet-parsing and capture-reporting behavior in `src/lab.c` and `src/main.c` is **functionally strong**: the compiled release binary produces exact output on `malformed.pcap` (matching `malformed.txt` line-for-line), handles little- and big-endian pcap files identically, handles `snaplen.pcap` (`cksum=partial`), and halts cleanly on `truncated.pcap` with exit code `2` and an error on `stderr`.

However, the submission currently falls short on several explicit assignment and rubric requirements:
1. **CLI parsing (`src/main.c`):** Does not use `getopt` as required by Task 1.
2. **Layer 3 modularity (`src/lab.h` / `src/lab.c`):** Does not expose the requested frame-decoding function or flow table in `src/lab.h`; `report_capture` is a 270-line monolithic function with deep nesting and several unreachable/redundant branches.
3. **Unit test coverage (`tests/lab-test.c`):** Only **9 tests** exist. `format_mac` (declared in `src/lab.h`) is **never tested**, `gcov` reports **71.95% line coverage** (318/442 lines) and **46.55% branch-taken coverage** (far below the required 100%), and most malformed/edge cases from Task 3 are untested.
4. **Documentation (`README.md`):** Still contains starter `TODO` placeholders, empty Three Layers subsections, and an uncompleted Wireshark section.

### Rubric Breakdown

| # | Criterion | Max | Rating | Summary |
| - | :-------- | --: | -----: | :------ |
| 1 | pcap files read in both byte orders, truncated/malformed rejected with exit 2, no read past buffer | 15 | **14** | Both byte orders, pcapng, truncation, and bounds checks work. Minor: `main.c` skips `getopt`; `pcap_reader_init` lacks `data == NULL` guard when `length >= 24`. |
| 2 | Ethernet decoded & dispatched on EtherType; ARP requests & replies reported | 10 | **10** | Cleanly decodes Ethernet and ARP ops `1`, `2`, and other ops (`ARP op=...`). Matches `day-in-the-life.pcap` and `malformed.pcap`. |
| 3 | IPv4 decoded, options, header checksum, fragments, total length vs frame length | 15 | **14** | Behavior is accurate across all captures. Minor deduction: `report_capture` re-parses raw IPv4 header bytes after `parse_ipv4` returns `PARSE_TRUNCATED`. |
| 4 | TCP & UDP decoded, flags formatted, checksums verified over pseudo header | 20 | **19** | Accurate flag formatting, payload lengths, and `ok`/`bad`/`none`/`partial` checksum states. Minor: `format_tcp_flags` lacks NULL/zero-size guard; `partial` ORs `snap_truncated` unconditionally. |
| 5 | Flow summary correct, Wireshark section of README shows agreement | 15 | **8** | Flow summary logic matches `Assignment.md` and `malformed.txt` (8/8 for code, minus dead `endpoint_before` code), **0/7** for missing Wireshark README section. |
| 6 | Parsing separated from file I/O, every parser bounded by length | 5 | **3.5** | File I/O is isolated in `main.c` and parsers are length-bounded, but Layer 3 lacks the Task 2 split (`decode_frame` + `FlowTable` + `report_capture`). |
| 7 | Unity tests cover every function in `lab.h` with 100% coverage | 10 | **3** | 9 tests pass, but `format_mac` is completely untested, `src/lab.c` line coverage is 71.95%, and most Task 3 edge cases are absent. |
| 8 | No leaks/crashes under `make leak-test`; `README.md` replaced; CI green | 10 | **4** | Memory allocations (`flows.items`, `data`) are freed cleanly in source, but `README.md` is unfinished and ASan is disabled on Windows in `Makefile`. |
| **Total** | | **100** | **~75.5** | **Strong parser implementation; incomplete test suite and README.** |

---

## 2. Program Review (`src/*`)

### 2.1 Observed Execution & Capture Verification

Running the existing binaries (`.\build\release\myapp.exe` and `.\build\tests\myapp_t.exe`) produced the following verified results:

- **`p4-captures/malformed.pcap` vs `p4-captures/malformed.txt`:** Exact match (`Compare-Object` returned zero differences, exit code `0`). All 23 frames and both summary lines (`UDP 10.0.0.1:5000 <> 10.0.0.2:6000 packets=1 bytes=47`, `TCP 10.0.0.1:5000 <> 10.0.0.2:80 packets=1 bytes=54`) match character-for-character.
- **`p4-captures/day-in-the-life.pcap` and `day-in-the-life-be.pcap`:** Identical 24-frame output and 5-flow summary (`TCP 68.85.2.101:49152 <> 64.233.169.105:80 packets=13 bytes=4403`, matching the assignment example). Frame 15 shows `cksum=bad`, and frame 18 shows the retransmission with `cksum=ok`.
- **`p4-captures/snaplen.pcap`:** Exits `0`; frames 1–4, 13, 15, 16, 18 report `cksum=partial`; shorter frames report `cksum=ok`; flow summary retains full `bytes` from wire/original lengths.
- **`p4-captures/truncated.pcap`:** Prints frames 1–12, prints `record data runs past end of file at frame 13` on `stderr`, omits the flow summary, and exits with status `2`.
- **CLI flags & exit codes:**
  - No arguments: prints `Usage: myapp [-s] <capture>` and exits `0`.
  - Invalid flag (`-x`): prints usage and exits `1`.
  - Summary flag (`-s day-in-the-life.pcap`): prints only the 5 flow summary lines (no frame lines, no blank line) and exits `0`.
- **Compiler diagnostics:** `gcc -fsyntax-only` with all Makefile release warning flags (`-Wall -Wextra -Wformat=2 -Wconversion -Wsign-conversion -Wimplicit-fallthrough -Werror=...`) passed cleanly with **0 warnings** on `src/lab.c`, `src/main.c`, and `tests/lab-test.c`.

### 2.2 CLI Parsing (`src/main.c`)

- **Requirement gap (`getopt`):** Task 1 explicitly states: *"Use `getopt` for the parsing."* `src/main.c` (lines 23–36) instead uses a manual `for` loop with `strcmp(argv[i], "-s") == 0`. Note that the manual loop also rejects `-s -s` (returning exit `1`) and prints only the single-line `Usage: myapp [-s] <capture>` rather than the two option description lines.
- **File loading:** Reads the entire file into a heap buffer via `fopen("rb")` / `fseek` / `ftell` / `malloc` / `fread`, passes it to `report_capture`, and frees `data`. Handles empty files safely by allocating `1` byte when `length == 0`.

### 2.3 Modularity & Three-Layer Architecture (`src/lab.h` & `src/lab.c`)

Task 2 specifies splitting `src/lab.h` into three layers:
1. **The pcap reader (Layer 1 — Well implemented):**
   - `pcap_reader_init` and `pcap_reader_next` operate strictly on in-memory `(const uint8_t *data, size_t length)` buffers with zero file I/O and zero heap allocation.
   - Multi-byte fields are decoded byte-by-byte with shifts (`read_order16`, `read_order32`), avoiding struct-casting alignment/endianness bugs.
   - **Minor bug:** `pcap_reader_init` (`src/lab.c:55-70`) checks `reader == NULL` and `length < 24`, but does **not** check `data == NULL`. Passing `(reader, NULL, 24, ...)` causes a null pointer dereference at `data[0]`.
2. **The header parsers & helpers (Layer 2 — Mostly well implemented):**
   - `parse_ethernet`, `parse_arp`, `parse_ipv4`, `parse_tcp`, and `parse_udp` all take `(const uint8_t *data, size_t length, *Header *header)` and perform no I/O or allocation.
   - `internet_checksum`, `internet_checksum_valid`, `format_ipv4`, `format_mac`, and `format_tcp_flags` are cleanly declared.
   - **Code duplication:** `internet_checksum` (lines 258–273), `internet_checksum_valid` (lines 275–290), and `pseudo_checksum_sum` (lines 408–431) repeat the same 16-bit one's-complement summation and carry-folding loop three times.
   - **Missing safety guard:** `format_tcp_flags` (`src/lab.c:314`) lacks the `if (output == NULL || output_size == 0) return;` guard present in `format_ipv4` and `format_mac`.
   - **Layer boundary leak in `parse_ipv4`:** `parse_ipv4` (`src/lab.c:200-211`) populates `*header` *before* returning `PARSE_TRUNCATED` when `total_length > length`. Because `report_capture` needs to allow `total_length > ip_captured` under snaplen truncation while rejecting `ihl * 4 > ip_captured`, `report_capture` (`src/lab.c:533-543`) duplicates header checks directly on raw `ip[]` bytes instead of relying purely on `ParseStatus`.
3. **Decoding and reporting (Layer 3 — Poorly modularized):**
   - Task 2 explicitly requests: *"A function that walks one frame down the stack using the parsers and produces its line, a flow table, and a function that runs a whole capture and writes the report to a `FILE *`."*
   - `src/lab.h` exposes **only** `report_capture`. Frame decoding, transport checksum verification, flow-table operations, and report formatting are fused into a single 270-line function (`src/lab.c:456-726`) reaching 8–9 levels of indentation. This makes individual frame decoding impossible to unit-test without wrapping bytes in a full pcap container and reading back a `FILE *`.

### 2.4 Dead Code & Unreachable Branches in `src/lab.c`

Several blocks in `src/lab.c` are dead or unreachable, which harms maintainability and blocks 100% branch/line coverage:
- **`endpoint_before` & `find_or_add_flow` (`src/lab.c:353-404`):** `endpoint_before` is called in an `if/else` where **both** branches assign `ip_a`/`ip_b` identically, and lines 401–404 immediately overwrite the exact same fields again. `endpoint_before` line 359 (`return port_a < port_b;`) and lines 395–398 are unexecuted dead code.
- **Redundant IPv4 truncation check (`src/lab.c:537-555`):** When `ip_status == PARSE_TRUNCATED` and the `if` at line 533 passes, `total_length > ip_captured` is already guaranteed, making `read_be16(ip + 2) <= ip_captured` (line 538) always false and making the later check `if (ip_total_truncated && !snap_truncated)` (lines 554–555) unreachable.
- **Unreachable `ihl_bytes > ip_available` checks (`src/lab.c:573-574`, `632-633`):** `parse_ipv4` already guarantees `ihl_bytes <= ip_captured` and `ihl_bytes <= ipv4.total_length`, so `ihl_bytes > ip_available` is always false for both TCP and UDP.
- **TCP/UDP `partial` flag (`src/lab.c:591-592`, `648`):** `partial` uses `|| snap_truncated`. While valid for normal captures where snaplen truncates the IP packet, if a frame had Ethernet padding cut by snaplen while keeping the full IP datagram, it would still mark `cksum=partial`.

---

## 3. Test Suite Review (`tests/lab-test.c`)

### 3.1 `src/lab.h` Function Coverage

All 9 existing Unity tests pass (`9 Tests 0 Failures 0 Ignored`), but `tests/lab-test.c` does **not** cover every function declared in `src/lab.h`:

| Function in `src/lab.h` | Tested in `tests/lab-test.c`? | Notes |
| :--- | :--- | :--- |
| `pcap_reader_init` | Partial | Tests LE, BE, `< 24` bytes, pcapng. Misses bad magic, bad major version, bad link type, `NULL` reader. |
| `pcap_reader_next` | Partial | Tests `PCAP_END` and truncated record data. Misses reading a valid record (LE & BE), truncated record header, `captured > original`, uninitialized reader. |
| `parse_ethernet` | Partial | Tests `PARSE_OK` and `PARSE_TOO_SHORT`. Misses `NULL` data. |
| `parse_arp` | Partial | Tests `PARSE_OK` only. Misses `< 28` bytes and illegal hardware/protocol/length fields. |
| `parse_ipv4` | Partial | Tests `PARSE_OK` with options (`IHL=6`). Misses `< 20` bytes, bad version, `IHL < 5`, `IHL` past length, `total_length < header`, `total_length > length`. |
| `parse_tcp` | Partial | Tests `PARSE_OK` and `< 20` bytes. Misses `data_offset < 5` and header running past length. |
| `parse_udp` | Partial | Tests `PARSE_OK` and `length < 8`. Misses `< 8` bytes. |
| `internet_checksum` | Partial | Tests odd-length input `{0x00, 0x01, 0x00, 0x02, 0x00}` (sum = `3`). Never triggers carry folding (`sum >> 16 != 0`). |
| `internet_checksum_valid` | Partial | Tests `{0x00, 0x01, 0xff, 0xfe}` (sum = `0xffff`). Never tests odd-length or carry-folding branches. |
| `format_ipv4` | Partial | Tests `8.8.8.8`. Misses NULL/0-size guard. |
| **`format_mac`** | **NO (0%)** | **Completely untested anywhere in `tests/lab-test.c`.** |
| `format_tcp_flags` | Partial | Tests `S.` only. Misses `none` and other flag combinations (`F`, `R`, `P`, `U`, `E`, `W`). |
| `report_capture` | Minimal | Tests one 2-packet bidirectional TCP exchange (`summary_only=false`, bad checksum). Never checks UDP, ARP, IPv4 errors/fragments/options/unknown proto, Ethernet unknown type/padding, snaplen, `-s` (`summary_only=true`), or pcap errors at frame 0/N. |

### 3.2 `gcov` Coverage Metrics

Running `gcov -n -b build/tests/lab.c.gcno` on the existing test build coverage data shows:
- **Lines executed:** **71.95% of 442** (124 lines unexecuted)
- **Branches executed:** **78.62% of 290**
- **Branches taken at least once:** **46.55% of 290**
- **Calls executed:** **73.08% of 78**

Key uncovered blocks (`#####` in `gcov`):
- Lines 56–57, 80–81, 91–92, 95–96, 107–108, 114–115, 125–126 (pcap error paths)
- Lines 141, 155, 163, 182, 187, 190, 194, 198, 210, 222, 226, 243 (header parser error paths)
- Lines 270, 284, 287, 425, 428 (checksum carry-folding and odd-length validation paths)
- Lines 304–311 (`format_mac` — entire function)
- Lines 330–331 (`format_tcp_flags` `"none"` path)
- Lines 463–464, 481–483, 497, 500–520, 533–545, 555, 559, 562–574, 581, 595, 604, 631–694 (`report_capture` — almost all protocol branches: ARP, malformed frames, bad IP checksum, fragments, UDP, non-TCP/UDP IPv4, non-IP/ARP Ethernet, `cksum=ok`, `cksum=partial`, `cksum=none`, pcap error reporting).

### 3.3 Task 3 Required Test Matrix

| Task 3 Requirement | Status in `tests/lab-test.c` |
| :--- | :--- |
| Pcap file in each byte order | **Partial** — LE tested; BE only calls `pcap_reader_init`, never `pcap_reader_next`. |
| Cut off inside file header | **Pass** (`testPcapCutoffAndPcapng`). |
| Cut off inside record header | **Missing**. |
| Cut off inside record's data | **Pass** (`testPcapRecordAndTruncatedData`). |
| Each malformed case in Task 1, one byte array each | **Missing** — only Ethernet `<14`, TCP `<20`, and UDP `len<8` are tested; missing malformed ARP, all 5 malformed IPv4 cases, TCP `doff<5` / truncated header, UDP `<8` / `len > ipv4 payload`, and pcap header/record errors. |
| IPv4 header with options (transport not at byte 20) | **Partial** — `parse_ipv4` tested with `IHL=6`, but never tested in `report_capture` to verify transport offset `IHL * 4`. |
| Frame with Ethernet padding | **Missing**. |
| Frame cut short by snaplen | **Missing**. |
| Checksum over odd number of bytes | **Pass** (`testChecksumHelpers`). |
| Checksum whose sum carries more than once | **Missing** (even single carry is never triggered!). |
| Flow seen in both directions | **Pass** (`testCaptureReportAndReverseFlow`), though assertions only check `"TCP"` and `"packets=2"` without verifying `bytes=108` or exact formatting. |

### 3.4 Remaining Task 5–8 Gaps
- **Task 5 (100% coverage):** Currently at 71.95% lines; additionally, unreachable branches in `src/lab.c` (lines 389–399, 537–543, 554–555, 573–574, 632–633) must be cleaned up before 100% branch coverage is even achievable.
- **Task 6 (`make leak` / `make leak-test`):** On Linux CI, ASan is enabled; in `Makefile` on Windows (`OS == Windows_NT`), ASan flags are omitted. Code inspection shows `flows.items` and `data` are freed on all paths.
- **Task 7 (`README.md`):** Still has `TODO:` markers, empty Design subsections, and an uncompleted Wireshark section (missing flow comparison table, discrepancy notes, and answers to the 4 capture questions).

---

## 4. Prompt, Reasoning, and Token Usage Log

### 4.1 Prompt Log

1. **User Prompt 1 (2026-12-04T21:51:38-07:00):**
   > Given Assignment.md rate the program (src/*) and tests (tests/*) on whether it meets stated requirements. The modularity, testability, and proper header anmd file parsing in lab.c, whether tests/lab-test.c is covering all of and testing lab.c in accordance with the rubric. Keep a log of the prompts, reasoning, and token usage summary in a file called geminiHydrogenReview.md

### 4.2 Reasoning & Verification Log

1. **Workspace Discovery:** Listed workspace files via PowerShell `Get-ChildItem -Recurse -File` to map `Assignment.md`, `Captures.md`, `PCAP_FORMAT.md`, `src/*`, `tests/*`, `p4-captures/*`, `Makefile`, `README.md`, `.github/workflows/ci.yml`, and existing build artifacts.
2. **Specification & Source Inspection:** Read `Assignment.md`, `Captures.md`, `PCAP_FORMAT.md`, `src/lab.h`, `src/main.c`, `src/lab.c` (all 726 lines), `tests/lab-test.c` (all 230 lines), `Makefile`, `README.md`, `p4-captures/malformed.txt`, `submission-report.md`, and `.github/workflows/ci.yml`.
3. **Behavioral Verification:**
   - Ran `.\build\tests\myapp_t.exe`: 9/9 Unity tests passed.
   - Ran `.\build\release\myapp.exe` against all 5 captures (`malformed.pcap`, `day-in-the-life.pcap`, `day-in-the-life-be.pcap`, `snaplen.pcap`, `truncated.pcap`) and CLI edge cases (no args -> exit 0, `-x` -> exit 1, `-s` -> exit 0, `truncated.pcap` -> exit 2 with stderr message).
   - Diffed `malformed.pcap` output against `p4-captures/malformed.txt` using `Compare-Object`: zero differences.
4. **Static & Coverage Audit:**
   - Checked compiler warnings via `gcc -fsyntax-only` with the Makefile's hardening/warning flags: zero warnings on `src/*` and `tests/lab-test.c`.
   - Inspected coverage via `gcov -n -b build/tests/lab.c.gcno` and `gcov -t -b build/tests/lab.c.gcno`: observed 71.95% line coverage across 442 lines, identified untested `format_mac`, missing Task 3 error/edge cases, and unreachable/dead branches in `src/lab.c` (`endpoint_before`, lines 537–543, 554–555, 573–574, 632–633).
5. **Rubric Synthesis:** Evaluated all findings against the 8-item rubric in `Assignment.md` and compiled this report (`geminiHydrogenReview.md`).

### 4.3 Token Usage & Context Telemetry Summary

> [!NOTE]
> Exact billed/API token counts (prompt tokens, cached tokens, thinking tokens, completion tokens) are managed by the host runtime and are **not exposed** to the model inside its tool environment. Below is an exact summary of observable I/O sizes from this session; check the host CLI/UI usage panel for authoritative API token counts.

| Category | Observable Volume | Notes |
| :--- | :--- | :--- |
| **User Prompt** | 1 prompt (~368 characters / ~63 words) | Verbatim request logged in Section 4.1. |
| **Files Read** | 12 files (79,858 bytes total) | `Assignment.md` (13,708 B), `Captures.md` (2,035 B), `PCAP_FORMAT.md` (2,718 B), `src/lab.h` (2,869 B), `src/main.c` (2,138 B), `src/lab.c` (30,406 B), `tests/lab-test.c` (7,308 B), `Makefile` (6,315 B), `README.md` (1,219 B), `malformed.txt` (919 B), `submission-report.md` (9,824 B), `ci.yml` (399 B). |
| **Commands Executed** | 14 PowerShell tool calls | Directory listing, `myapp_t.exe`, 5 capture runs + CLI exit code checks, `gcovr` check, `gcov` coverage summaries, `gcc -fsyntax-only` warning checks. |
| **Files Written** | 1 file (`geminiHydrogenReview.md`) | Review report and prompt/reasoning/telemetry log. |
| **Authoritative API Tokens** | *Not observable from tool runtime* | Retrieve exact input/reasoning/output token totals from the Antigravity CLI/host session metrics. |
