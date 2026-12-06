# Group 6 — File Compression Tool Using Huffman Coding

A lossless file compression and decompression system built for our Design and Analysis of Algorithms (DAA) mini project. It combines a high-performance **C++17** Huffman coding engine, a **Python Flask** REST API, and an interactive **React + Vite** web application.

## Objectives
- Implement lossless binary-safe Huffman compression and decompression from scratch in C++17.
- Guarantee deterministic tree reconstruction and data integrity via a unified `HUF6` binary container format with IEEE 802.3 CRC-32 verification.
- Provide an interactive web GUI displaying real-time byte frequency analysis, Huffman tree visualization, binary code tables, and compression statistics directly from the C++ engine.

---

## Group 6 Members & Responsibilities

| Member | Role & Module |
| :--- | :--- |
| **Michael Tesfaye** | Team Leader, React + Vite GUI, Flask API integration, and system integration |
| **Wudase Asrat** | File handling and byte frequency analysis (`FrequencyAnalyzer`) |
| **Nathnael Abayneh** | Huffman tree construction and visualization data (`HuffmanTree`) |
| **Jerusalem Wondwosen** | Huffman code generation and MSB-first bit I/O (`CodeTable`, `HuffmanCodeGenerator`, `BitWriter`, `BitReader`) |
| **Mubarek Muhammed** | File compression and binary header serialization (`Compressor`, `CompressedFileHeader`) |
| **Tsion Birhanu** | File decompression, CRC-32 integrity verification, and byte-for-byte verifier (`Decompressor`, `Verifier`, `crc32`) |

---

## Technologies Used
- **Core Engine:** C++17 (GCC / MSYS2 MinGW-w64)
- **Backend API:** Python 3, Flask, Flask-CORS
- **Frontend GUI:** React 18, Vite 5, Lucide React, SVG visualization
- **Version Control:** Git & GitHub (feature branches + Pull Requests)

---

## Getting Started

For step-by-step beginner instructions, troubleshooting, and an example walkthrough, see **[docs/USER_GUIDE.md](docs/USER_GUIDE.md)**.

- **Requirements:** Windows, `g++` (C++17), Python 3.10+ (`pip`), Node.js 18+ (`npm`), Git.
- **1. Build C++ Engine** (from project root):
  ```powershell
  mkdir build -Force | Out-Null
  g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Iinclude `
    src/FrequencyAnalyzer.cpp src/bit_reader.cpp src/bit_writer.cpp `
    src/code_generator.cpp src/code_table.cpp src/compressor.cpp `
    src/crc32.cpp src/decompressor.cpp src/file_format.cpp `
    src/huffman_tree.cpp src/verifier.cpp src/huffman_cli.cpp `
    -o build/huffman_cli.exe
  ```
- **2. Start Backend** (Terminal 1):
  ```powershell
  cd backend
  pip install -r requirements.txt
  python app.py
  ```
- **3. Start Frontend** (Terminal 2):
  ```powershell
  cd frontend
  cmd /c npm install
  cmd /c npm run dev
  ```
- **4. Open App:** Visit **`http://localhost:5173`** in your browser.

---

## Project Architecture

```text
Group-6-huffman-file-compression/
├── include/huffman/          # Shared C++17 public headers
│   ├── FrequencyAnalyzer.h   # Member 2: streaming byte frequency counter
│   ├── huffman_node.hpp      # Shared tree node struct
│   ├── huffman_tree.hpp      # Member 3: deterministic min-heap tree + JSON export
│   ├── code_table.hpp        # Member 4: 256-entry prefix-free code map
│   ├── code_generator.hpp    # Member 4: tree traversal code generator
│   ├── bit_writer.hpp        # Member 4: MSB-first bit packer
│   ├── bit_reader.hpp        # Member 4: MSB-first bit reader with padding support
│   ├── file_format.hpp       # Unified 28-byte HUF6 v1 header specification
│   ├── crc32.hpp             # IEEE 802.3 CRC-32 checksum
│   ├── compressor.hpp        # Member 5: streaming file/stream compressor
│   └── decompressor.hpp      # Member 6: header validator, decoder, byte verifier
├── src/                      # C++17 implementations + unified huffman_cli.cpp
├── tests/                    # Unit and end-to-end C++17 test suites
├── backend/                  # Python Flask API wrapping build/huffman_cli.exe
│   ├── app.py
│   └── requirements.txt
├── frontend/                 # React + Vite web application
│   └── src/
│       ├── App.jsx
│       └── components/       # FrequencyChart, HuffmanTreeVisualizer, CodeTableView
├── Makefile                  # Build targets (cli, test, clean)
└── README.md
```

### Unified `.huf` Binary Format (`HUF6` v1)
- **0–3:** Magic bytes `HUF6`
- **4:** Format version (`1`)
- **5:** Trailing zero-padding bits (`0..7`)
- **6–7:** Unique symbol count (`uint16_t` LE, `0..256`)
- **8–15:** Original file size (`uint64_t` LE)
- **16–23:** Encoded payload bit count (`uint64_t` LE)
- **24–27:** Original data IEEE 802.3 CRC-32 (`uint32_t` LE)
- **28+:** `symbol_count` entries of `(1B symbol, 8B frequency LE)` in ascending symbol order, followed by MSB-first payload bits.

---

## Features
- **Dashboard:** Live C++17 engine health check and system overview.
- **Analyze & Compress:** Upload any text or binary file (including empty and single-byte files), inspect Shannon entropy, view byte frequency charts, explore the interactive SVG Huffman tree (zoom & click nodes for path codes), search the binary code table, and download the `.huf` archive.
- **Decompress & Verify:** Upload a `.huf` file, reconstruct the exact `(frequency, creation_order)` Huffman tree, decode the payload, verify IEEE 802.3 CRC-32 integrity, and download the restored file.

---

## Installation Requirements
- **C++17 Compiler:** `g++` (MSYS2 MinGW-w64 on Windows, or GCC/Clang on Linux/macOS)
- **Python:** Python 3.10+ with `pip` (`flask`, `flask-cors`)
- **Node.js:** Node.js 18+ and `npm`

---

## Build Instructions (Windows / MSYS2)

Create the `build/` directory and compile the static CLI executable:

```powershell
mkdir build -Force | Out-Null
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Iinclude `
  src/FrequencyAnalyzer.cpp src/bit_reader.cpp src/bit_writer.cpp `
  src/code_generator.cpp src/code_table.cpp src/compressor.cpp `
  src/crc32.cpp src/decompressor.cpp src/file_format.cpp `
  src/huffman_tree.cpp src/verifier.cpp src/huffman_cli.cpp `
  -o build/huffman_cli.exe
```

If `make` is available (MSYS2/Linux/macOS):
```bash
make cli
make test
```

---

## Testing Instructions

Compile and run all six C++17 test suites directly on Windows PowerShell:

```powershell
$core = "src/FrequencyAnalyzer.cpp src/bit_reader.cpp src/bit_writer.cpp src/code_generator.cpp src/code_table.cpp src/compressor.cpp src/crc32.cpp src/decompressor.cpp src/file_format.cpp src/huffman_tree.cpp src/verifier.cpp"

g++ -std=c++17 -O2 -static -Iinclude -Itests $core tests/test_code_generation_bit_io.cpp -o build/test_code_gen.exe; .\build\test_code_gen.exe
g++ -std=c++17 -O2 -static -Iinclude -Itests $core tests/frequency_analyzer_test.cpp -o build/test_freq.exe; .\build\test_freq.exe
g++ -std=c++17 -O2 -static -Iinclude -Itests $core tests/test_huffman_tree.cpp -o build/test_tree.exe; .\build\test_tree.exe
g++ -std=c++17 -O2 -static -Iinclude -Itests $core tests/test_file_compression.cpp -o build/test_comp.exe; .\build\test_comp.exe
g++ -std=c++17 -O2 -static -Iinclude -Itests $core tests/test_decompression.cpp -o build/test_decomp.exe; .\build\test_decomp.exe
g++ -std=c++17 -O2 -static -Iinclude -Itests $core tests/test_integration.cpp -o build/test_integration.exe; .\build\test_integration.exe
```

---

## Running the Web Application

1. **Install backend dependencies & start Flask (Terminal 1):**
   ```powershell
   pip install -r backend/requirements.txt
   python backend/app.py
   ```
   The API listens on `http://127.0.0.1:5000`.

2. **Install frontend dependencies & start React + Vite (Terminal 2):**
   ```powershell
   cd frontend
   cmd /c npm install
   cmd /c npm run dev
   ```
   Open **`http://localhost:5173`** in your browser.

---

## Example CLI Workflow

```powershell
# 1. Analyze a file and emit JSON frequencies, codes, and tree
.\build\huffman_cli.exe analyze sample.txt --json

# 2. Compress a file to .huf
.\build\huffman_cli.exe compress sample.txt sample.txt.huf --json

# 3. Decompress and verify CRC-32
.\build\huffman_cli.exe decompress sample.txt.huf restored.txt --json
```

---

## Application Screenshots

### Main Dashboard
![Main Dashboard](docs/screenshots/dashboard.png)

Live C++17 engine health status, `HUF6` v1 container format overview, and Group 6 module summary.

### Compression Results & Statistics
![Compression Statistics and Results](docs/screenshots/compression-results.png)

File upload, real-time compression metrics (original size, compressed size, space saved %, CRC-32, execution time), and `.huf` download.

### Interactive Huffman Tree Visualization
![Interactive Huffman Tree Visualization](docs/screenshots/huffman-tree.jpg)

SVG Huffman tree built by the C++17 engine with `0`/`1` edge labels, zoom controls, and clickable node inspection.

### Frequency Analysis & Binary Code Table
![Frequency Analysis and Binary Code Table](docs/screenshots/frequency-and-code-table.jpg)

Byte frequency distribution chart alongside the searchable, prefix-free binary Huffman code table.

### Decompression & CRC-32 Verification
![Decompression and CRC-32 Verification](docs/screenshots/decompression-verification.png)

Decompression results confirming `CRC-32 Verification: PASSED`, restored file size, execution time, and download link for the recovered file.

*(See [docs/USER_GUIDE.md](docs/USER_GUIDE.md) for the full step-by-step walkthrough.)*
