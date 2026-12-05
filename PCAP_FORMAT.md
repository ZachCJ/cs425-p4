# PCAP Formatting

Each files starts with a header that is followed by one record per captured frame.

## File Header Format - 24 bytes

|   Offset    |   Size  |   File Header Field                               |
| :---------- | ------- | ------------------------------------------------: |
|   0         |    4    |   Magic  number, `0xa1b2c3d4`                     |
|   4         |    2    |   Major version, 2                                |
|   6         |    2    |   Minor version, 4                                |
|   8         |    4    |   Time zone offset, always 0                      |
|   12        |    4    |   Timestamp accuracy, always 0                    |
|   16        |    4    |   Snaplen, the most bytes kept of any one frame   |
|   20        |    4    |   Link type, 1 for Ethernet                       |

Each Record header is followed by the frame's data bytes

## Record Header - 16 bytes

|   Offset    |   Size  |   Record Header Field                                         |
| :---------- | ------- | ------------------------------------------------:             |
|   0         |    4    |   Timestamp, seconds sicne the epoch                          |
|   4         |    4    |   Timestamp, microseconds                                     |
|   8         |    4    |   Captured length, the number of frame bytes that follow      |
|   12        |    4    |   Original length, the frame's length on the wire             |

## Notes - from the assignment

The pcap headers are in the byte order of the machine that wrote the file, and the magic number is how you tell. Read the first four bytes as little endian: if you get `0xa1b2c3d4` the file is little endian. Read them as big endian: if you get `0xa1b2c3d4` it is big endian. Anything else is not a pcap file. The frames themselves are always in network order (big endian), whoever wrote the file.

Do not read the pcap headers by casting a pointer to a struct, and do not use `ntohs` on them. Build every value a byte at a time with shifts. That way the byte order is a decision you make and not an accident of the machine you happen to be on, and you never read an unaligned field.

The captured length is less than the original length when the capture was taken with a small snaplen (`tcpdump -s 96`). That frame is not broken, the capture just did not keep all of it. Your program decodes the headers it has and does not pretend to have the rest.

> ### Tip
>
> Wireshark saves in pcapng by default, which is a different format. If you save a capture to test with, pick **Wireshark/tcpdump/... - pcap** in the Save As dialog. A pcapng file starts with the bytes `0a 0d 0d 0a`.
