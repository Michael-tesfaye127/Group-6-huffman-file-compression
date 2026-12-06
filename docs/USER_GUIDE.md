# Group 6 Huffman File Compression — User Guide

Welcome to the **Group 6 Huffman File Compression Tool** user guide. This guide explains how to download, set up, build, run, and use the application on Windows from scratch—even if you are new to C++, Python, or React.

---

## A. Project Overview

The Huffman File Compression Tool reduces file sizes losslessly using **Huffman coding**—a classic greedy algorithm that assigns shorter binary codes to frequent bytes and longer codes to rare bytes. Because it operates on raw bytes (`0–255`), it works on **both text and binary files**.

The application has three connected layers:
1. **C++17 Engine (`build/huffman_cli.exe`):** Does all the real algorithm work—counting byte frequencies, building the deterministic Huffman tree, generating prefix-free binary codes, compressing files into the `HUF6` format, decompressing them, and verifying **IEEE 802.3 CRC-32** checksums.
2. **Python Flask Backend (`backend/app.py`):** Runs on `http://127.0.0.1:5000`. Receives uploaded files from the browser, runs `huffman_cli.exe` safely in temporary job folders, returns JSON results, and serves compressed/restored files for download.
3. **React + Vite Frontend (`frontend/`):** Runs on `http://localhost:5173`. Provides a web dashboard with interactive frequency charts, an interactive SVG Huffman tree, a searchable binary code table, compression statistics, CRC-32 verification status, and download buttons.

---

## B. System Requirements

You need a **Windows** computer with the following tools installed:

| Software | Purpose | How to Verify in Terminal |
| :--- | :--- | :--- |
| **Git** | Clone the repository | `git --version` |
| **C++17 Compiler (`g++`)** | Compile the C++17 engine (e.g., MSYS2 MinGW-w64) | `g++ --version` |
| **Python 3.10+ & `pip`** | Run the Flask backend API | `python --version` and `pip --version` |
| **Node.js 18+ & `npm`** | Run the React + Vite frontend | `node --version` and `cmd /c npm --version` |

> [!NOTE]
> On Windows PowerShell, `npm.ps1` may be blocked by Windows execution policy. Whenever you run `npm` in **PowerShell**, prefix it with `cmd /c` (for example, `cmd /c npm install`) or use `npm.cmd`. In **Command Prompt (`cmd`)** or **Git Bash**, `npm install` works directly.

---

## C. Download and Setup

### 1. Clone the GitHub Repository
Open a terminal (PowerShell, Command Prompt, or Git Bash) in the folder where you want to store the project, then run:

```powershell
git clone https://github.com/Michael-tesfaye127/Group-6-huffman-file-compression.git
cd Group-6-huffman-file-compression
```

### 2. Open the Project in VS Code
```powershell
code .
```
*(Or open VS Code and choose **File → Open Folder…** and select `Group-6-huffman-file-compression`.)*

### 3. Compile the C++17 Engine
The Flask backend expects the compiled executable at `build/huffman_cli.exe` (it does **not** compile the C++ code automatically).

Run the command for your shell from the **project root folder**:

**PowerShell:**
```powershell
mkdir build -Force | Out-Null
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Iinclude `
  src/FrequencyAnalyzer.cpp src/bit_reader.cpp src/bit_writer.cpp `
  src/code_generator.cpp src/code_table.cpp src/compressor.cpp `
  src/crc32.cpp src/decompressor.cpp src/file_format.cpp `
  src/huffman_tree.cpp src/verifier.cpp src/huffman_cli.cpp `
  -o build/huffman_cli.exe
```

**Command Prompt (`cmd`):**
```cmd
if not exist build mkdir build
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Iinclude ^
  src/FrequencyAnalyzer.cpp src/bit_reader.cpp src/bit_writer.cpp ^
  src/code_generator.cpp src/code_table.cpp src/compressor.cpp ^
  src/crc32.cpp src/decompressor.cpp src/file_format.cpp ^
  src/huffman_tree.cpp src/verifier.cpp src/huffman_cli.cpp ^
  -o build/huffman_cli.exe
```

**Git Bash / MSYS2 (or if `make` is installed):**
```bash
mkdir -p build
g++ -std=c++17 -O2 -static -Wall -Wextra -Wpedantic -Iinclude \
  src/FrequencyAnalyzer.cpp src/bit_reader.cpp src/bit_writer.cpp \
  src/code_generator.cpp src/code_table.cpp src/compressor.cpp \
  src/crc32.cpp src/decompressor.cpp src/file_format.cpp \
  src/huffman_tree.cpp src/verifier.cpp src/huffman_cli.cpp \
  -o build/huffman_cli.exe
```
*(If you have `make` installed, `make cli` runs the same build.)*

### 4. Install Backend Dependencies
From the project root:
```powershell
cd backend
pip install -r requirements.txt
cd ..
```

### 5. Install Frontend Dependencies
From the project root:

- **PowerShell:**
  ```powershell
  cd frontend
  cmd /c npm install
  cd ..
  ```
- **Command Prompt or Git Bash:**
  ```cmd
  cd frontend
  npm install
  cd ..
  ```

---

## D. How to Run the Complete Application

You need **two terminals open at the same time** in VS Code (click the `+` icon in VS Code's Terminal panel to open a second terminal).

### C++ Engine Note
The C++ engine (`build/huffman_cli.exe`) is **compiled separately** in Section C.3. Once `build/huffman_cli.exe` exists, Flask launches it automatically for every request. Only rebuild it if you edit `.cpp` or `.hpp` files.

### Terminal 1: Start the Flask Backend
In Terminal 1, navigate to the `backend` folder and start Flask:

```powershell
cd backend
python app.py
```
*(If you use a Python virtual environment, activate it first with `.\.venv\Scripts\Activate.ps1` in PowerShell before running `python app.py`.)*

You should see:
```text
 * Serving Flask app 'app'
 * Running on http://127.0.0.1:5000
```
Keep Terminal 1 running.

### Terminal 2: Start the React + Vite Frontend
In Terminal 2, navigate to the `frontend` folder and start Vite:

- **PowerShell:**
  ```powershell
  cd frontend
  cmd /c npm run dev
  ```
- **Command Prompt or Git Bash:**
  ```cmd
  cd frontend
  npm run dev
  ```

You should see:
```text
  VITE v5.x.x  ready in ... ms
  ➜  Local:   http://localhost:5173/
```
Keep Terminal 2 running.

### Open the Application in Your Browser
Open your web browser and go to:

**`http://localhost:5173`**

---

## E. How to Use the Application

1. **Open the Dashboard:**
   - Check the top-right status pill: it should say **C++17 Engine Online** (green).
   - The Dashboard cards confirm **Backend Status: Connected**, **C++17 CLI Engine: Ready**, **Container Format: HUF6 v1**, and **Integrity Check: CRC-32 IEEE**.

   ![Main Dashboard](screenshots/dashboard.png)
   *Main Dashboard showing live C++17 engine status and Group 6 module overview.*
2. **Select a File to Analyze or Compress:**
   - Click the **Analyze & Compress** tab.
   - Click **Choose File** and pick any text or binary file (up to 64 MB).
3. **Analyze Byte Frequencies:**
   - Click **Analyze Only** to inspect the file without creating a `.huf` archive.
   - You will see **Original Size**, **Unique Symbols** (how many distinct byte values `0–255` appear), and **Shannon Entropy** (theoretical minimum bits per byte).
4. **View the Frequency Chart:**
   - Scroll to **Frequency Analysis**. Each bar shows a byte symbol, its hex code (`0x41`), exact count, and percentage of the file. Use **Sort** to switch between highest frequency and byte order.
5. **Explore the Interactive Huffman Tree:**
   - In **Interactive Huffman Tree Visualization**, green nodes are **leaves** (actual byte symbols + frequency) and slate nodes are **internal nodes** (combined frequencies).
   - Edge labels `0` and `1` show the bit assigned to each branch.
   - Use `+` / `-` / reset buttons to zoom, and **click any node** to highlight its path from the root and view its exact binary **Path Code**.
   - *(Note: For trees with more than 520 nodes, SVG rendering is skipped for browser speed; use the Code Table below it.)*

   ![Interactive Huffman Tree Visualization](screenshots/huffman-tree.jpg)
   *Interactive SVG Huffman tree with `0`/`1` edge labels, internal nodes, and green leaf nodes.*

6. **View the Frequency Chart & Binary Huffman Code Table:**
   - Scroll to **Frequency Analysis** and **Binary Huffman Code Table**. Frequent symbols have shorter bit sequences (e.g., `0`, `10`), and rare symbols have longer ones. Use the search box to filter by character, hex, or binary code.

   ![Frequency Analysis and Binary Code Table](screenshots/frequency-and-code-table.jpg)
   *Side-by-side Frequency Analysis bar chart and searchable Binary Huffman Code Table.*

7. **Compress the File & Read the Statistics:**
   - Click **Compress (.huf)**.
   - Review **Original Size**, **Compressed Size** (28-byte `HUF6` header + frequency table + bit-packed payload), **Space Saved (%)**, **CRC-32**, and **Execution Time (ms)**.
   - *(Small or already-random files may show negative Space Saved because the `.huf` header stores the frequency table needed for lossless decoding.)*

   ![Compression Statistics and Results](screenshots/compression-results.png)
   *Compression results showing original size, compressed `.huf` size, space saved %, CRC-32, and the green download button.*
8. **Download the Compressed `.huf` File:**
   - Click the green **Download `<filename>.huf`** button to save the compressed file to your computer.
9. **Upload a `.huf` File for Decompression:**
   - Click the **Decompress & Verify** tab.
   - Choose the `.huf` file you downloaded and click **Decompress & Verify CRC-32**.
10. **Verify CRC-32 Integrity & Download the Recovered File:**
    - Look for the green banner: **`CRC-32 Verification: PASSED`** along with the matching hex checksum. This proves the restored bytes match the original file's CRC-32 checksum bit-for-bit.
    - Click the green **Download `<restored-filename>`** button to save the recovered file.

    ![Decompression and CRC-32 Verification](screenshots/decompression-verification.png)
    *Decompress & Verify tab showing `CRC-32 Verification: PASSED`, restored size, and the download button.*

---

## F. Troubleshooting

| Problem | Cause & Solution |
| :--- | :--- |
| **`g++` is not recognized** | MinGW-w64 / MSYS2 is not installed or not in your Windows `PATH`. Install MSYS2, install `mingw-w64-ucrt-x86_64-gcc`, add `C:\msys64\ucrt64\bin` to `PATH`, and restart VS Code. |
| **`python` or `pip` is not recognized** | Python is not installed or wasn't added to `PATH` during setup. Reinstall Python 3.10+ and check **"Add Python to PATH"**, or try `py -m pip install -r requirements.txt` and `py app.py`. |
| **`npm` blocked in PowerShell (`UnauthorizedAccess` on `npm.ps1`)** | Windows PowerShell execution policy blocks `.ps1` scripts. Run `cmd /c npm install` and `cmd /c npm run dev` in PowerShell, or switch your VS Code terminal to **Command Prompt** / **Git Bash**. |
| **Port `5000` or `5173` already in use** | Another server is already using that port. Close the old terminal running Flask/Vite, or for Vite run `cmd /c npm run dev -- --port 5174` and open `http://localhost:5174`. |
| **Status pill shows `Engine Offline` / Backend unavailable** | Flask (`python app.py`) is not running in Terminal 1. Start Flask on port `5000` and refresh `http://localhost:5173`. |
| **`C++ engine binary (build/huffman_cli) not found`** | You haven't compiled `huffman_cli.exe` yet. Run the `g++` build command from Section C.3 in the project root so `build/huffman_cli.exe` exists. |
| **Invalid `.huf` file error (`BAD_MAGIC` / `TOO_SMALL` / `CORRUPT_HEADER`)** | The uploaded file is not a valid `HUF6` compressed file or its header was truncated/modified. Only upload `.huf` files created by this compressor. |
| **CRC verification failure (`CHECKSUM_MISMATCH`)** | The `.huf` file was corrupted or modified after compression. The decompressor refuses to write a corrupted output file. Re-compress the original file. |
| **Upload rejected (`FILE_TOO_LARGE`)** | Flask enforces a **64 MB** upload limit (`MAX_CONTENT_LENGTH`). Choose a file smaller than 64 MB. |

---

## G. Example Complete Workflow

1. Create a small text file named `notes.txt` with repeated text (e.g., `"Group 6 Huffman Compression DAA Project! "` repeated 20 times).
2. Open `http://localhost:5173` and verify **C++17 Engine Online**.
3. Go to **Analyze & Compress**, select `notes.txt`, and click **Analyze Only**.
   - Inspect the frequency bars, click a leaf in the Huffman tree to see its binary path, and check the code table.
4. Click **Compress (.huf)**.
   - Note the **Space Saved** percentage and **CRC-32** checksum (for example, `0x...`).
   - Click **Download `notes.txt.huf`**.
5. Switch to **Decompress & Verify**, select `notes.txt.huf`, and click **Decompress & Verify CRC-32**.
6. Confirm the green **`CRC-32 Verification: PASSED`** banner shows the **exact same CRC-32** checksum, then click **Download `notes.txt`**.
7. Open the downloaded `notes.txt` in VS Code or Notepad—its contents match the original file byte-for-byte.
