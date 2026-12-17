# fxstr bench: baseline-gcc16-mingw

- date: 2026-12-17T20:25:22
- compiler: g++ (gcc) - g++ (x86_64-posix-seh-rev1, Built by MinGW-Builds project) 16.2.0
- platform: Windows-10-10.0.19045-SP0
- runs: 3 (minimum reported)

| probe | compile ms | expanded lines | peak constexpr ops | .text bytes | object bytes | gcc alloc KB |
| --- | --- | --- | --- | --- | --- | --- |
| p0_header_only | 1023 | 74855 | n/a | n/a | n/a | 113664 |
| p1_plus_chain_16 | 1142 | 74872 | n/a | n/a | n/a | n/a |
| p1_plus_chain_64 | 1380 | 74872 | n/a | n/a | n/a | n/a |
| p1_plus_chain_256 | 2987 | 74872 | 30617 | n/a | n/a | 246784 |
| p3_substr_chain_48 | 1169 | 74875 | 8562 | n/a | n/a | 123904 |
| p5_empty | 48 | 7 | n/a | n/a | n/a | n/a |
| p4_codegen | n/a | n/a | n/a | 632 | 2304 | n/a |
