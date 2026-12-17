# fxstr bench: final

- date: 2026-12-17T20:52:46
- compiler: g++ (gcc) - g++ (x86_64-posix-seh-rev1, Built by MinGW-Builds project) 16.2.0
- platform: Windows-10-10.0.19045-SP0
- runs: 3 (minimum reported)

| probe | compile ms | expanded lines | peak constexpr ops | .text bytes | object bytes | gcc alloc KB |
| --- | --- | --- | --- | --- | --- | --- |
| p0_header_only | 975 | 74986 | n/a | n/a | n/a | 113664 |
| p1_plus_chain_16 | 1003 | 75003 | n/a | n/a | n/a | n/a |
| p1_plus_chain_64 | 1133 | 75003 | n/a | n/a | n/a | n/a |
| p1_plus_chain_256 | 1824 | 75003 | 10231 | n/a | n/a | 175104 |
| p2_concat_parts_256 | 1022 | 75001 | 25967 | n/a | n/a | n/a |
| p3_substr_chain_48 | 1048 | 75006 | 8562 | n/a | n/a | 121856 |
| p5_empty | 40 | 7 | n/a | n/a | n/a | n/a |
| p4_codegen | n/a | n/a | n/a | 632 | 2304 | n/a |
