# The captures

Download [p4-captures.zip](p4-captures) and unzip it in the root of your repository. It holds five captures and one expected output:

| File                      | What is in it                                                                                                                                                                   |
| :------------------------ | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `day-in-the-life.pcap`    | 24 frames: DHCP, an IPv6 frame, ARP, DNS, an HTTP fetch with one corrupted segment and its retransmission, and one traceroute probe with the router's ICMP time exceeded reply  |
| `day-in-the-life-be.pcap` | The same 24 frames, written by a big endian machine                                                                                                                             |
| `snaplen.pcap`            | The same 24 frames, captured with a snaplen of 96, so long frames were cut short                                                                                                |
| `truncated.pcap`          | `day-in-the-life.pcap` with the file cut off in the middle of frame 13                                                                                                          |
| `malformed.pcap`          | 23 frames, most of them broken in one specific way                                                                                                                              |
| `malformed.txt`           | What your program must print for `malformed.pcap`                                                                                                                               |

The capture was taken on the laptop. That matters in one place: frames the laptop receives arrive padded to the 60 byte Ethernet minimum, and frames it sends are captured before the network card pads them.
