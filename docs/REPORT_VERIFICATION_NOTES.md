# Report Verification Notes — Group 6 Huffman File Compression

## 1. Deliverables Created
- **`docs/Group_6_Huffman_File_Compression_Report.docx`**: Complete editable Microsoft Word academic report (A4, 1-inch margins, Times New Roman 12 pt, 1.5 line spacing, justified body text, `Heading 1`/`2`/`3` styles, automatic Word TOC field, numbered figures and tables, 6 custom architecture/algorithm diagrams, and all 5 real GUI screenshots).
- **`docs/Group_6_Huffman_File_Compression_Report.pdf`**: **Not generated automatically.** Microsoft Word COM automation (`WINWORD.EXE` headless) stalled in the background session, and LibreOffice (`soffice`) is not installed. See Section 4 for the 10-second manual PDF export step in Word.

---

## 2. Verified Facts Used in the Report
Every technical claim in the report was verified directly against `main` (`2898d18`) and `integration-final` (`be88a3f`):
- **Core C++17 Engine:** 11 headers in `include/huffman/`, 12 `.cpp` files in `src/` (including `huffman_cli.cpp`), compiled statically (`-std=c++17 -O2 -static`) to `build/huffman_cli.exe`.
- **Unified `HUF6` v1 Header:** 28-byte little-endian fixed header (`magic="HUF6"`, `version=1`, `paddingBits` at offset 5, `symbol_count` at 6..7, `originalSize` at 8..15, `encodedBits` at 16..23, `crc32` IEEE 802.3 `0xEDB88320` at 24..27), followed by ascending `9 * N` `(symbol, frequency)` entries and MSB-first payload.
- **Deterministic Tree Rule:** `HuffmanTree::build()` in both compression and decompression uses `std::priority_queue` ordered by `(frequency, creation_order)`.
- **CLI & Flask API:** `huffman_cli` supports `analyze`, `compress`, `decompress` with `--json`; `backend/app.py` (`127.0.0.1:5000`, 64 MB limit) exposes `/api/health`, `/api/analyze`, `/api/compress`, `/api/decompress`, `/api/download/<job_id>/<filename>` via `subprocess.run()` without `shell=True`.
- **React + Vite Frontend:** `frontend/` (`localhost:5173`) with Dashboard, Analyze & Compress, Decompress & Verify, Frequency Chart, Interactive SVG Tree (skipped above 520 nodes), Binary Code Table, and downloads.
- **Verified Test Results:**
  - `test_code_gen`: `10/10 passed`
  - `test_freq`: `All frequency analyzer tests passed.`
  - `test_tree`: `9/9 passed`
  - `test_comp`: `5/5 passed`
  - `test_decomp`: `37/37 passed`
  - `test_integration`: `7/7 passed`
  - Flask `test_client` & live Vite proxy HTTP E2E round-trips + `vite build` (`1,584` modules): passed.
- **GitHub Attribution:** All 6 members' commits and emails verified from `git log` on `main` (`2898d18`) and PR #6.

---

## 3. Items Not Available / Explicitly Marked
- **Student IDs & Instructor Name:** Omitted / not invented (instructor contact `yetulema@gmail.com` is listed as contact only). Add student IDs or instructor's full name on the Title Page if required by your department.
- **Acknowledgment:** Written as a neutral `[Draft for group review]` paragraph for the group to personalize.
- **Experimental Performance Benchmarks:** Formal throughput (MB/s), memory profiling, and corpus-wide compression-ratio tables were not measured and are explicitly noted as future work rather than fabricated.
- **Exact Word Page Count:** `python-docx` confirms `6,560` words (`5,070` body + `1,490` table words), `15` `Heading 1` sections with page breaks, `69` `Heading 2` sections, `19` tables/code blocks, and `11` embedded figures (~30–34 pages at 1.5 line spacing). Exact rendered page count should be confirmed when opening in Word.

---

## 4. Checklist Before Final Submission
1. Open `docs/Group_6_Huffman_File_Compression_Report.docx` in **Microsoft Word**.
2. Right-click the **Table of Contents** → **Update Field** → **Update entire table** so Word populates exact page numbers.
3. Review the **Title Page** (add Student IDs / Instructor name if needed) and **Acknowledgment** draft.
4. Confirm the bottom-right page count in Word is within **25–35 pages**.
5. Export PDF via **File → Save As → PDF** (`docs/Group_6_Huffman_File_Compression_Report.pdf`).
