import json
import os
import re
import shutil
import struct
import subprocess
import time
import uuid
import zlib
from pathlib import Path

try:
    from compression import zstd
    HAS_ZSTD = True
except ImportError:
    zstd = None
    HAS_ZSTD = False

from flask import Flask, jsonify, request, send_file
from flask_cors import CORS
from werkzeug.utils import secure_filename

REPO_ROOT = Path(__file__).resolve().parent.parent
CLI_CANDIDATES = [
    REPO_ROOT / "build" / "huffman_cli.exe",
    REPO_ROOT / "build" / "huffman_cli",
]
JOBS_DIR = Path(__file__).resolve().parent / "jobs"
JOBS_DIR.mkdir(parents=True, exist_ok=True)

UUID_RE = re.compile(r"^[0-9a-f]{32}$")
MAX_UPLOAD_BYTES = 64 * 1024 * 1024  # 64 MB

# Shared 20-byte compact container header for secondary lossless algorithms:
#   [0..3]   4B  magic = b"G6DF" (DEFLATE) or b"G6ZS" (Zstandard)
#   [4]      1B  version = 1
#   [5]      1B  algorithm = 2 (DEFLATE) or 3 (Zstandard)
#   [6..7]   2B  reserved = 0
#   [8..15]  8B  original_size (uint64 LE)
#   [16..19] 4B  crc32 (uint32 LE)
G6DF_MAGIC = b"G6DF"
G6ZS_MAGIC = b"G6ZS"
CONTAINER_VERSION = 1
ALGO_DEFLATE = 2
ALGO_ZSTD = 3
CONTAINER_HEADER_FMT = "<4sBBHQI"  # 4+1+1+2+8+4 = 20 bytes
CONTAINER_HEADER_SIZE = struct.calcsize(CONTAINER_HEADER_FMT)

app = Flask(__name__)
app.config["MAX_CONTENT_LENGTH"] = MAX_UPLOAD_BYTES
CORS(app)


def find_cli_binary() -> Path | None:
    env_path = os.environ.get("HUFFMAN_CLI_PATH")
    if env_path:
        p = Path(env_path)
        if p.is_file():
            return p
    for candidate in CLI_CANDIDATES:
        if candidate.is_file():
            return candidate
    return None


def make_error(message: str, status_code: int = 400, error_code: str = "BAD_REQUEST"):
    return jsonify({"ok": False, "errorCode": error_code, "error": message}), status_code


def save_uploaded_file():
    if "file" not in request.files:
        return None, make_error("No file part in request.", 400, "MISSING_FILE")
    file_storage = request.files["file"]
    if not file_storage or not file_storage.filename:
        return None, make_error("No file selected.", 400, "EMPTY_FILENAME")

    safe_name = secure_filename(file_storage.filename)
    if not safe_name:
        safe_name = "uploaded_file.bin"

    job_id = uuid.uuid4().hex
    job_dir = JOBS_DIR / job_id
    job_dir.mkdir(parents=True, exist_ok=True)

    input_path = job_dir / safe_name
    file_storage.save(input_path)
    return (job_id, job_dir, safe_name, input_path), None


def run_cli(args: list[str]) -> tuple[dict | None, tuple | None]:
    cli = find_cli_binary()
    if cli is None:
        return None, make_error(
            "C++ engine binary (build/huffman_cli) not found. Build it first.",
            500,
            "ENGINE_NOT_FOUND",
        )

    try:
        proc = subprocess.run(
            [str(cli), *args],
            capture_output=True,
            text=True,
            timeout=60,
            check=False,
        )
    except subprocess.TimeoutExpired:
        return None, make_error("C++ engine timed out.", 504, "ENGINE_TIMEOUT")
    except OSError as exc:
        return None, make_error(f"Failed to launch C++ engine: {exc}", 500, "ENGINE_LAUNCH_ERROR")

    if proc.returncode != 0:
        err_text = (proc.stderr or proc.stdout or "").strip()
        try:
            err_json = json.loads(err_text)
            return None, (
                jsonify({
                    "ok": False,
                    "errorCode": err_json.get("errorCode", "ENGINE_ERROR"),
                    "error": err_json.get("error", "C++ engine failed."),
                }),
                422 if proc.returncode == 2 else 400,
            )
        except json.JSONDecodeError:
            return None, make_error(err_text or "C++ engine returned an error.", 422, "ENGINE_ERROR")

    try:
        payload = json.loads(proc.stdout)
    except json.JSONDecodeError as exc:
        return None, make_error(f"Invalid JSON from C++ engine: {exc}", 500, "INVALID_ENGINE_JSON")

    return payload, None


def compress_container(raw: bytes, output_path: Path, magic: bytes, algo_id: int, compress_fn) -> tuple[int, float]:
    t0 = time.perf_counter()
    orig_size = len(raw)
    crc_val = zlib.crc32(raw) & 0xFFFFFFFF
    compressed_payload = compress_fn(raw)
    header = struct.pack(
        CONTAINER_HEADER_FMT,
        magic,
        CONTAINER_VERSION,
        algo_id,
        0,
        orig_size,
        crc_val,
    )
    output_path.write_bytes(header + compressed_payload)
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    return output_path.stat().st_size, elapsed_ms


def decompress_container(
    input_path: Path,
    output_path: Path,
    expected_magic: bytes,
    expected_algo: int,
    algo_label: str,
    decompress_fn,
) -> tuple[dict | None, tuple | None]:
    t0 = time.perf_counter()
    data = input_path.read_bytes()
    if len(data) < CONTAINER_HEADER_SIZE:
        return None, make_error("Compressed file is too small to be a valid archive.", 422, "TOO_SMALL")

    magic, version, algo, reserved, orig_size, expected_crc = struct.unpack(
        CONTAINER_HEADER_FMT, data[:CONTAINER_HEADER_SIZE]
    )
    if magic != expected_magic:
        return None, make_error("Invalid container magic signature.", 422, "BAD_MAGIC")
    if version != CONTAINER_VERSION:
        return None, make_error(f"Unsupported container version: {version}.", 422, "UNSUPPORTED_VERSION")
    if algo != expected_algo or reserved != 0:
        return None, make_error("Corrupt container header metadata.", 422, "CORRUPT_HEADER")

    try:
        restored = decompress_fn(data[CONTAINER_HEADER_SIZE:])
    except Exception as exc:
        return None, make_error(f"{algo_label} decompression failed: {exc}", 422, "CORRUPT_DATA")

    if len(restored) != orig_size:
        return None, make_error(
            f"Restored size ({len(restored)}) does not match header ({orig_size}).",
            422,
            "CORRUPT_DATA",
        )

    actual_crc = zlib.crc32(restored) & 0xFFFFFFFF
    if actual_crc != expected_crc:
        return None, make_error(
            "CRC-32 checksum mismatch (file is corrupted).",
            422,
            "CHECKSUM_MISMATCH",
        )

    output_path.write_bytes(restored)
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    return {
        "ok": True,
        "operation": "decompress",
        "selectedAlgorithm": algo_label,
        "compressedSizeBytes": len(data),
        "restoredSizeBytes": orig_size,
        "headerSizeBytes": CONTAINER_HEADER_SIZE,
        "crc32": f"0x{expected_crc:08X}",
        "checksumOk": True,
        "executionTimeMs": round(elapsed_ms, 3),
        "uniqueSymbols": None,
        "entropyBitsPerByte": None,
        "frequencies": [],
        "codeTable": [],
        "tree": None,
    }, None


@app.errorhandler(413)
def handle_file_too_large(_err):
    return make_error("Uploaded file exceeds 64 MB limit.", 413, "FILE_TOO_LARGE")


@app.get("/api/health")
def health():
    cli = find_cli_binary()
    algos = ["Huffman Coding (HUF6)", "DEFLATE (zlib)"]
    if HAS_ZSTD:
        algos.append("Zstandard (G6ZS)")
    return jsonify({
        "ok": True,
        "service": "group6-huffman-backend",
        "engineAvailable": cli is not None,
        "enginePath": str(cli) if cli is not None else None,
        "algorithms": algos,
    })


@app.post("/api/analyze")
def analyze():
    saved, err = save_uploaded_file()
    if err is not None:
        return err
    job_id, job_dir, safe_name, input_path = saved

    try:
        payload, cli_err = run_cli(["analyze", str(input_path), "--json"])
        if cli_err is not None:
            return cli_err
        payload["jobId"] = job_id
        payload["inputFilename"] = safe_name
        return jsonify(payload)
    finally:
        shutil.rmtree(job_dir, ignore_errors=True)


@app.post("/api/compress")
def compress():
    saved, err = save_uploaded_file()
    if err is not None:
        return err
    job_id, job_dir, safe_name, input_path = saved

    huf_name = f"{safe_name}.huf"
    huf_path = job_dir / huf_name
    deflate_name = f"{safe_name}.g6z"
    deflate_path = job_dir / deflate_name
    zstd_name = f"{safe_name}.g6zst"
    zstd_path = job_dir / zstd_name

    # 1. Primary C++17 Huffman engine (provides frequencies, tree, codeTable, HUF6 file)
    payload, cli_err = run_cli(["compress", str(input_path), str(huf_path), "--json"])
    if cli_err is not None:
        shutil.rmtree(job_dir, ignore_errors=True)
        return cli_err

    huf_size = huf_path.stat().st_size
    orig_size = int(payload["originalSizeBytes"])
    raw_bytes = input_path.read_bytes()

    # 2. Secondary DEFLATE (zlib level 9) candidate including 20-byte G6DF header
    deflate_size, deflate_ms = compress_container(
        raw_bytes,
        deflate_path,
        G6DF_MAGIC,
        ALGO_DEFLATE,
        lambda b: zlib.compress(b, level=9),
    )

    # 3. Secondary Zstandard (stdlib compression.zstd level 9) candidate including 20-byte G6ZS header
    zstd_size = None
    zstd_ms = 0.0
    if HAS_ZSTD:
        zstd_size, zstd_ms = compress_container(
            raw_bytes,
            zstd_path,
            G6ZS_MAGIC,
            ALGO_ZSTD,
            lambda b: zstd.compress(b, level=9),
        )

    if input_path.exists():
        input_path.unlink(missing_ok=True)

    candidates = {
        "originalBytes": orig_size,
        "huffmanBytes": huf_size,
        "deflateBytes": deflate_size,
        "zstdBytes": zstd_size,
    }
    payload["candidates"] = candidates
    payload["jobId"] = job_id
    payload["inputFilename"] = safe_name

    options = [
        ("Huffman Coding (HUF6)", huf_size, huf_name, huf_path, 0.0, int(payload["headerSizeBytes"])),
        ("DEFLATE (zlib)", deflate_size, deflate_name, deflate_path, deflate_ms, CONTAINER_HEADER_SIZE),
    ]
    if HAS_ZSTD and zstd_size is not None:
        options.append(("Zstandard (G6ZS)", zstd_size, zstd_name, zstd_path, zstd_ms, CONTAINER_HEADER_SIZE))

    # Pick smallest total size; Python's min is stable so Huffman wins ties
    best_label, best_size, best_name, best_path, best_extra_ms, best_hdr = min(options, key=lambda item: item[1])

    for _, _, _, p, _, _ in options:
        if not (orig_size > 0 and best_size < orig_size and p == best_path):
            p.unlink(missing_ok=True)

    if orig_size > 0 and best_size < orig_size:
        ratio = best_size / orig_size
        saved_pct = (1.0 - ratio) * 100.0
        payload["reduced"] = True
        payload["selectedAlgorithm"] = best_label
        payload["compressedSizeBytes"] = best_size
        payload["headerSizeBytes"] = best_hdr
        if best_label != "Huffman Coding (HUF6)":
            payload["payloadSizeBytes"] = best_size - best_hdr
            payload["compressionRatio"] = round(ratio, 6)
            payload["spaceSavedPercent"] = round(saved_pct, 4)
        payload["executionTimeMs"] = round(float(payload["executionTimeMs"]) + deflate_ms + zstd_ms, 3)
        payload["outputFilename"] = best_name
        payload["downloadUrl"] = f"/api/download/{job_id}/{best_name}"
    else:
        ratio = (best_size / orig_size) if orig_size > 0 else 0.0
        saved_pct = ((orig_size - best_size) / orig_size) * 100.0 if orig_size > 0 else 0.0
        payload["reduced"] = False
        payload["selectedAlgorithm"] = "None (Incompressible / Overhead)"
        payload["compressedSizeBytes"] = best_size
        payload["compressionRatio"] = round(ratio, 6)
        payload["spaceSavedPercent"] = round(saved_pct, 4)
        payload["outputFilename"] = None
        payload["downloadUrl"] = None
        payload["reason"] = (
            "No lossless size reduction was possible with Huffman (HUF6), DEFLATE (G6DF), "
            "or Zstandard (G6ZS). The file may already contain compressed data, high-entropy/random "
            "bytes, or be too small to offset header metadata. Your original file has not been modified."
        )

    return jsonify(payload)


@app.post("/api/decompress")
def decompress():
    saved, err = save_uploaded_file()
    if err is not None:
        return err
    job_id, job_dir, safe_name, input_path = saved

    lower = safe_name.lower()
    if lower.endswith(".huf") and len(safe_name) > 4:
        output_name = safe_name[:-4]
    elif lower.endswith(".g6z") and len(safe_name) > 4:
        output_name = safe_name[:-4]
    elif lower.endswith(".g6zst") and len(safe_name) > 6:
        output_name = safe_name[:-6]
    else:
        output_name = f"restored_{safe_name}"
    output_name = secure_filename(output_name) or "restored_file.bin"
    if output_name == safe_name:
        output_name = f"restored_{safe_name}"

    output_path = job_dir / output_name
    with input_path.open("rb") as fh:
        magic = fh.read(4)

    if magic == G6DF_MAGIC:
        payload, dec_err = decompress_container(
            input_path,
            output_path,
            G6DF_MAGIC,
            ALGO_DEFLATE,
            "DEFLATE (zlib)",
            zlib.decompress,
        )
        if dec_err is not None:
            shutil.rmtree(job_dir, ignore_errors=True)
            return dec_err
    elif magic == G6ZS_MAGIC:
        if not HAS_ZSTD:
            shutil.rmtree(job_dir, ignore_errors=True)
            return make_error("Zstandard decompression requires Python 3.14+ compression.zstd.", 500, "ZSTD_UNAVAILABLE")
        payload, dec_err = decompress_container(
            input_path,
            output_path,
            G6ZS_MAGIC,
            ALGO_ZSTD,
            "Zstandard (G6ZS)",
            zstd.decompress,
        )
        if dec_err is not None:
            shutil.rmtree(job_dir, ignore_errors=True)
            return dec_err
    else:
        payload, cli_err = run_cli(["decompress", str(input_path), str(output_path), "--json"])
        if cli_err is not None:
            shutil.rmtree(job_dir, ignore_errors=True)
            return cli_err
        payload["selectedAlgorithm"] = "Huffman Coding (HUF6)"

    if input_path.exists():
        input_path.unlink(missing_ok=True)

    payload["jobId"] = job_id
    payload["inputFilename"] = safe_name
    payload["outputFilename"] = output_name
    payload["downloadUrl"] = f"/api/download/{job_id}/{output_name}"
    return jsonify(payload)


@app.get("/api/download/<job_id>/<filename>")
def download_file(job_id: str, filename: str):
    if not UUID_RE.match(job_id):
        return make_error("Invalid job ID.", 400, "INVALID_JOB_ID")

    safe_name = secure_filename(filename)
    if not safe_name or safe_name != filename:
        return make_error("Invalid filename.", 400, "INVALID_FILENAME")

    job_dir = (JOBS_DIR / job_id).resolve()
    target = (job_dir / safe_name).resolve()

    if job_dir.parent != JOBS_DIR.resolve() or target.parent != job_dir:
        return make_error("Access denied.", 403, "FORBIDDEN")

    if not target.is_file():
        return make_error("Requested file not found.", 404, "FILE_NOT_FOUND")

    return send_file(target, as_attachment=True, download_name=safe_name)


if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5000, debug=False)
