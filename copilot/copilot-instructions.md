# Copilot Instructions

## Project and build environment

This is a C packet-analysis project for CS425. It builds three variants of `myapp` with GNU Make:

- `make release` - `build/release/myapp`
- `make debug` - AddressSanitizer debug executable at `build/debug/myapp_d`
- `make test` - Unity test executable at `build/tests/myapp_t`
- `make debug-test` - AddressSanitizer test executable at `build/debug-test/myapp_td`
- `make all` - builds all four variants
- `make clean` - removes `build/` and `submission-report.md`

Source discovery is recursive and does not depend on the external `find` command: it uses a GNU Make wildcard helper on every platform. Directory creation selects POSIX `mkdir -p` on Unix and PowerShell directory creation on Windows. Debug and debug-test builds enable AddressSanitizer on Unix; MinGW/Windows builds use normal debug binaries because ASan runtimes are not guaranteed. The dev container is in `.devcontainer/devcontainer.json` and includes gcovr.

## Test and validation commands

Run the complete Unity suite with:

```bash
make test
make check
```

`make check` builds only if the test target is already current, then executes `build/tests/myapp_t`. There is currently no per-test Make target or Unity command-line test filter; tests are listed explicitly by `RUN_TEST(...)` in `tests/lab-test.c`. To run one test interactively, temporarily run only that test from the Unity `main()` runner, rebuild, and restore the runner afterward.

Other project checks:

```bash
make debug-test
make leak-test
make report
```

- `make leak-test` runs the ASan test binary.
- `make report` runs tests and writes HTML/text coverage reports under `build/report/`.
- `make leak` runs the ASan executable and is expected to invoke `myapp` with no arguments.

Run the finished program from the repository root:

```bash
./build/release/myapp p4-captures/day-in-the-life.pcap
./build/release/myapp -s p4-captures/day-in-the-life.pcap
./build/release/myapp malformed.pcap | diff - malformed.txt
```

The capture fixtures are under `p4-captures/`. `malformed.txt` is the exact expected output for `malformed.pcap`.

CI runs `make all`, `make check`, and `make leak-test` on pushes and pull requests to `master` (`.github/workflows/ci.yml`).

## Architecture

Keep implementation and I/O separated according to the three-layer design for the project:

1. **Pcap reader**: `src/lab.h`/`src/lab.c` should open no files and receive capture bytes already in memory. It parses a classic 24-byte pcap file header and 16-byte record headers, then returns one record at a time.
2. **Header parsers**: bounded parsing functions for Ethernet, ARP, IPv4, TCP, and UDP. Each parser takes pointer-and-length input and must return an explicit fit/legal-result indication. Include bounded Internet-checksum, address-formatting, and TCP-flags formatting helpers in this layer.
3. **Decoding and reporting**: walks one frame through Ethernet -> ARP/IPv4 -> TCP/UDP, builds exact frame text and a first-seen flow table, and runs the whole capture report through a `FILE *`.

`src/main.c` is the CLI/file-I/O boundary: parse `getopt` arguments, read the capture into memory, call the reporting layer, and translate parse/file failures into the required exit statuses. Do not add file I/O or allocation-heavy report logic to the header parsers.

The pcap and protocol formats are fixed by `PCAP_FORMAT.md` and `Captures.md`. Preserve exact output formatting and frame numbering.

## Parser and protocol conventions

- Every parser must verify bounds before reading or dereferencing bytes. Never cast pcap headers or packet headers to C structs and do not use host-aligned parsing for pcap headers.
- Decode pcap record lengths by manually reading bytes in the file's chosen endianness. Determine file byte order from the four-byte pcap magic; frame protocol fields are network byte order.
- Ethernet dispatch: fewer than 14 captured bytes is malformed; EtherType `0x0806` is ARP, `0x0800` is IPv4, and all others use `Ethernet type=`.
- Apply the project-defined malformed checks and report the first problem in the Ethernet -> ARP/IPv4 -> transport order. Malformed frames must not stop processing.
- IPv4 is limited to the IPv4 total length; ignore Ethernet padding. For options, transport offsets use IHL * 4, not a hard-coded 20 bytes.
- Fragments are reported rather than reassembled. Only unfragmented/first-fragment content should proceed to TCP or UDP parsing.
- TCP payload length comes from IPv4 total length minus IP header and TCP header lengths, not frame padding or capture length. UDP payload length comes from the UDP length field.
- UDP checksum `0` means none; otherwise verify over the pseudo-header and the whole segment. A checksum is partial when the capture was snaplen-truncated and does not contain all bytes needed.
- Flow identity is protocol plus unordered endpoint pairs. Preserve the side and port of the flow's first observed packet, count packets that produced a TCP/UDP report line, and sum original lengths.
- Record captured length and original length separately: snaplen truncation is partial data, while a record captured length exceeding original length or file data is malformed.

## Output and exit conventions

- Normal frame output is one exact line per frame, numbered from 1, with elapsed time to six decimal places.
- MAC addresses use lowercase colon-separated hex pairs; IP addresses use dotted decimal; numeric protocol values are decimal unless the format explicitly requires hexadecimal.
- TCP flag order is `F S R P U E W`, followed by `.` when ACK is set; use `none` when no flags are set.
- Flow summary appears after a blank line and in first-seen flow order. `-s` emits only flow lines and no blank line.
- Exit `0` for a complete capture and for no arguments (print usage), `1` for an invalid command line, and `2` for unreadable or malformed pcap input.
- On pcap file/record failure, preserve already decoded frame lines, report the reason and frame number on stderr, and omit the flow summary.

## Testing conventions

Unity tests live in `tests/lab-test.c` and use `tests/harness/unity.*`. Tests should use fixed byte arrays to exercise parser boundaries and malformed cases rather than reading captures for parser unit tests.

Keep `lab.h` declarations covered by Unity tests and keep parsing functions allocation-free and I/O-free. Test both pcap byte orders, cut-off file/record headers and data, Ethernet padding, snaplen truncation, IPv4 options, checksum carry/odd-byte cases, malformed protocol headers, and bidirectional flow aggregation.
