# CS425 P4 Change & Verification Log — Gemini 4 Hydrogen

**Repository:** `cs425-p4`  
**Date:** 2026-12-04  
**Model:** Gemini 4 Hydrogen (High)  
**Baseline Review:** [geminiHydrogenReview.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenReview.md) (kept unmodified)

---

## 1. Prompts Log (Continuation Phase)

1. **Prompt 1 (2026-12-04T22:00:49-07:00):**
   > /plan Now we are working on improving this score. Go through weak areas from that rating and improve then program and testing. Stop modifying the previous log file, and start a new one called geminiHydrogenChanges.md
2. **Prompt 2 (2026-12-04T22:02:38-07:00):**
   > /plan Yes fill out the those section in the readme, don't do the Experience section as I will fill that out
3. **Prompt 3 (2026-12-04T22:03:30-07:00):**
   > [Approved] implementation_plan.md
4. **Prompt 4 (2026-12-04T22:09:07-07:00):**
   > add the implementation_plan.md to the repository

---

## 2. Reasoning & Architecture Decisions

1. **CLI Compliance (`getopt` in `src/main.c`):**
   - Replaced the manual `for`/`strcmp` argument loop with `<unistd.h>` `getopt(argc, argv, "s")` (verified available in both Linux GCC and MinGW GCC).
   - Updated `print_usage()` to print the full usage block from `Assignment.md` and preserved exit codes (`0` on no args or valid run, `1` on invalid options/argument count, `2` on I/O or malformed pcap).
2. **Three-Layer Decomposition (`src/lab.h` & `src/lab.c`):**
   - **Layer 1 (`pcap_reader_init`, `pcap_reader_next`):** Added a `data == NULL` guard in `pcap_reader_init` before indexing `data[0]`.
   - **Layer 2 (`parse_*`, checksums, formatters):**
     - Adjusted `parse_ipv4` so an IHL exceeding `length` returns `PARSE_TOO_SHORT` (header does not fit), reserving `PARSE_TRUNCATED` strictly for `total_length > length` after populating `*header`. This eliminated raw-byte IPv4 header re-parsing in Layer 3.
     - Added an `output == NULL || output_size == 0` guard to `format_tcp_flags`.
     - Extracted shared static helpers `checksum_add_bytes()` and `checksum_fold()` used by `internet_checksum()`, `internet_checksum_valid()`, and `transport_checksum_is_valid()`.
   - **Layer 3 (`FlowTable`, `decode_frame`, `report_capture`):**
     - Promoted `Flow`, `FlowTable`, `flow_table_init()`, `flow_table_free()`, `flow_table_record()`, and `decode_frame()` into `src/lab.h` with Doxygen docstrings.
     - Split `report_capture` into focused helpers (`decode_arp_frame`, `decode_ipv4_frame`, `decode_tcp_segment`, `decode_udp_datagram`).
     - Removed dead `endpoint_before` code, redundant `ip_total_truncated && !snap_truncated` checks, unreachable `ihl_bytes > ip_available` branches, and the redundant `(udp.length > l4_available && !snap_truncated)` condition.
     - Added `fflush(output)` prior to printing `PCAP_ERROR` diagnostics on `error` so stdout frame lines flush before stderr errors.
     - Marked only the `realloc == NULL` OOM branch in `flow_table_record` with `GCOVR_EXCL_START`/`GCOVR_EXCL_STOP` as permitted by `Assignment.md` Task 5.
3. **100% Test & Function Coverage (`tests/lab-test.c`):**
   - Rewrote `tests/lab-test.c` into 8 comprehensive layer-structured Unity test suites covering **100% of functions declared in `src/lab.h`** (including previously untested `format_mac`, `flow_table_*`, and `decode_frame`) and all Task 3 edge cases (both endiannesses, truncated file header / record header / record data, pcapng/bad magic/bad version/bad link type, every Task 1 malformed protocol case, IPv4 options in `decode_frame`, Ethernet padding, snaplen truncation, multi-carry checksums, bidirectional flows, `-s` summary-only mode, and mid-capture errors).
4. **Documentation (`README.md`):**
   - Updated `Known Bugs or Issues`, `Design -> The Three Layers`, and `Wireshark` (flow table + `snaplen.pcap` frame 15 note + answers to all 4 capture questions grounded in `day-in-the-life.pcap`). Left `## Experience` `TODO` untouched for the user as requested.

---

## 3. Summary of Modified & Created Files

| File | Action | Size | Key Changes |
| :--- | :--- | ---: | :--- |
| [src/main.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/main.c) | Modified | 2,140 B | Switched CLI parsing to `getopt(argc, argv, "s")` with full usage text. |
| [src/lab.h](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.h) | Modified | 6,018 B | Documented 3-layer API; exposed `Flow`, `FlowTable`, `flow_table_*`, `decode_frame`. |
| [src/lab.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/src/lab.c) | Modified | 24,163 B | Refactored 3 layers, deduplicated checksums, removed dead/unreachable branches, added guards. |
| [tests/lab-test.c](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/tests/lab-test.c) | Modified | 29,810 B | Expanded to 8 suites covering all `lab.h` functions and Task 3 edge cases. |
| [README.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/README.md) | Modified | 5,943 B | Completed Design & Wireshark sections; left `## Experience` untouched. |
| [implementation_plan.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/implementation_plan.md) | Created | 15,588 B | Copied approved implementation plan artifact into repository root. |
| [geminiHydrogenChanges.md](file:///C:/Users/lunar/OneDrive/Documents/School/Archive/CS425/cs425-p4/geminiHydrogenChanges.md) | Created | — | Continuation prompt, reasoning, change, verification, and telemetry log. |

---

## 4. Verification Results (Post-Final Edit)

| Check | Command | Result |
| :--- | :--- | :--- |
| **Clean Build (all targets)** | `make clean; make all` | **PASS** — `debug`, `release`, `test`, `debug-test` built with 0 warnings/errors. |
| **Unit Tests** | `make check` (`./build/tests/myapp_t`) | **PASS** — `8 Tests 0 Failures 0 Ignored OK`. |
| **Coverage (`gcov`)** | `gcov -n -b build/tests/lab.c.gcno` | **99.76% of 423 lines** (only excluded `realloc == NULL` line 400 unexecuted -> **100% under `gcovr`**), **100.00% of 258 branches executed** (`94.57%` taken at least once), **100.00% of 85 calls**. |
| **Leak Targets** | `make leak; make leak-test` | **PASS** — Exit `0`, all 8 tests pass (note: Windows `Makefile` omits `-fsanitize=address`; run on Linux/CI for ASan). |
| **Malformed Capture** | `myapp.exe p4-captures\malformed.pcap` vs `malformed.txt` | **PASS** — Exit `0`, 0 diff lines. |
| **LE vs BE Captures** | `day-in-the-life.pcap` vs `day-in-the-life-be.pcap` | **PASS** — Exit `0`, 0 diff lines. |
| **Snaplen Capture** | `myapp.exe p4-captures\snaplen.pcap` | **PASS** — Exit `0`, frame 15 reports `cksum=partial`, flow summary uses wire bytes. |
| **Truncated Capture** | `myapp.exe p4-captures\truncated.pcap` | **PASS** — Exit `2`, prints frames 1–12 then `record data runs past end of file at frame 13` on `stderr`. |
| **CLI Exit Codes** | No args / `-x` / `-s` | **PASS** — Exit `0` (no args), `1` (`-x`), `0` (`-s`). |

---

## 5. Token Usage & Context Telemetry Summary

> [!NOTE]
> Authoritative API token counts (input, cached, thinking, output tokens) are managed by the host runtime and are **not exposed** inside tool outputs. Below are the exact observable I/O volumes for this continuation phase; check the Antigravity CLI/host session usage metrics for exact API token totals.

| Category | Observable Volume | Details |
| :--- | :--- | :--- |
| **User Prompts (Continuation)** | 4 prompts (~375 chars total) | Plan request, README scope clarification, plan approval, copy plan to repo. |
| **Additional Files Read** | 1 file slice + 1 artifact + 1 pcap inspect | `docs/submission-report-example.md` (80 lines), `implementation_plan.md` artifact (175 lines), read-only Python dump of `day-in-the-life.pcap` & `snaplen.pcap` headers. |
| **Workspace Files Written** | 7 files (`src/main.c`, `src/lab.h`, `src/lab.c`, `tests/lab-test.c`, `README.md`, `implementation_plan.md`, `geminiHydrogenChanges.md`) | Total workspace code/doc output ~83,662 bytes (excluding `geminiHydrogenChanges.md`). |
| **Artifacts Written** | 2 artifacts | `implementation_plan.md`, `walkthrough.md`. |
| **Commands Executed** | 10 PowerShell tool calls | `getopt`/tool checks, pcap header inspection, 2 full `make clean; make all` cycles, `make check`, `make leak`, `make leak-test`, `gcov`, capture/CLI regression checks. |
| **Authoritative API Tokens** | *Not observable from tool runtime* | Retrieve exact billed/session token counts from host runtime metrics. |
