# The two nano models

| | nano (`nano.bin`) | nano-big |
|---|---|---|
| file size | 288 KB | 1.17 MB |
| parameters | about 280,000 | about 1,170,000 |
| shape | width 64, 4 heads, 3 encoder + 2 decoder layers | width 128, 3 encoder + 3 decoder layers |
| trained on | a laptop-class CPU, about 100 minutes | one rented L4 GPU, 33 minutes |
| time per request, laptop CPU (numpy) | about 17 ms | about 38 ms |
| fits a 1.44 MB floppy | yes, five times over | yes |
