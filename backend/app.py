import json
import os
import re
import shutil
import subprocess
import uuid
from pathlib import Path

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


@app.errorhandler(413)
def handle_file_too_large(_err):
    return make_error("Uploaded file exceeds 64 MB limit.", 413, "FILE_TOO_LARGE")


@app.get("/api/health")
def health():
    cli = find_cli_binary()
    return jsonify({
        "ok": True,
        "service": "group6-huffman-backend",
        "engineAvailable": cli is not None,
        "enginePath": str(cli) if cli is not None else None,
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

    output_name = f"{safe_name}.huf"
    output_path = job_dir / output_name

    payload, cli_err = run_cli(["compress", str(input_path), str(output_path), "--json"])
    if cli_err is not None:
        shutil.rmtree(job_dir, ignore_errors=True)
        return cli_err

    if input_path.exists():
        input_path.unlink(missing_ok=True)

    payload["jobId"] = job_id
    payload["inputFilename"] = safe_name
    payload["outputFilename"] = output_name
    payload["downloadUrl"] = f"/api/download/{job_id}/{output_name}"
    return jsonify(payload)


@app.post("/api/decompress")
def decompress():
    saved, err = save_uploaded_file()
    if err is not None:
        return err
    job_id, job_dir, safe_name, input_path = saved

    if safe_name.lower().endswith(".huf") and len(safe_name) > 4:
        output_name = safe_name[:-4]
    else:
        output_name = f"restored_{safe_name}"
    output_name = secure_filename(output_name) or "restored_file.bin"
    if output_name == safe_name:
        output_name = f"restored_{safe_name}"

    output_path = job_dir / output_name
    payload, cli_err = run_cli(["decompress", str(input_path), str(output_path), "--json"])
    if cli_err is not None:
        shutil.rmtree(job_dir, ignore_errors=True)
        return cli_err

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
