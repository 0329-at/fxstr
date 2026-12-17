# fxstr bench: after-concat

- date: 2026-12-17T20:30:50
- compiler: g++ (gcc) - g++ (x86_64-posix-seh-rev1, Built by MinGW-Builds project) 16.2.0
- platform: Windows-10-10.0.19045-SP0
- runs: 3 (minimum reported)

| probe | compile ms | expanded lines | peak constexpr ops | .text bytes | object bytes | gcc alloc KB |
| --- | --- | --- | --- | --- | --- | --- |
| p0_header_only | 1077 | 74977 | n/a | n/a | n/a | 113664 |
| p1_plus_chain_16 | 1101 | 74994 | n/a | n/a | n/a | n/a |
| p1_plus_chain_64 | 1220 | 74994 | n/a | n/a | n/a | n/a |
| p1_plus_chain_256 | 2073 | 74994 | 10231 | n/a | n/a | 175104 |
| p2_concat_parts_256 | 1108 | 74992 | 25967 | n/a | n/a | n/a |
| p3_substr_chain_48 | 1177 | 74997 | 8562 | n/a | n/a | 121856 |
| p5_empty | 43 | 7 | n/a | n/a | n/a | n/a |
| p4_codegen | n/a | n/a | n/a | 632 | 2304 | n/a |
