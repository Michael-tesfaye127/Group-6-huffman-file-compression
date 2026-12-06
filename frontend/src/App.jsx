import { useEffect, useState } from 'react';
import {
  Activity,
  AlertCircle,
  CheckCircle2,
  Download,
  FileArchive,
  FileCheck2,
  LayoutDashboard,
  ShieldCheck,
  Upload,
} from 'lucide-react';
import CodeTableView from './components/CodeTableView';
import FrequencyChart from './components/FrequencyChart';
import HuffmanTreeVisualizer from './components/HuffmanTreeVisualizer';

function formatBytes(bytes) {
  if (bytes === undefined || bytes === null) return '—';
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(2)} KB`;
  return `${(bytes / (1024 * 1024)).toFixed(2)} MB`;
}

export default function App() {
  const [tab, setTab] = useState('dashboard');
  const [health, setHealth] = useState(null);
  const [selectedFile, setSelectedFile] = useState(null);
  const [decompressFile, setDecompressFile] = useState(null);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState('');
  const [result, setResult] = useState(null);

  useEffect(() => {
    fetch('/api/health')
      .then((res) => res.json())
      .then((data) => setHealth(data))
      .catch(() => setHealth({ ok: false, engineAvailable: false }));
  }, []);

  async function submitFile(endpoint, file) {
    if (!file) {
      setError('Please select a file first.');
      return;
    }
    setLoading(true);
    setError('');
    try {
      const formData = new FormData();
      formData.append('file', file);
      const res = await fetch(endpoint, { method: 'POST', body: formData });
      const data = await res.json();
      if (!res.ok || !data.ok) {
        throw new Error(data.error || `Request failed (${res.status})`);
      }
      setResult(data);
    } catch (err) {
      setError(err.message || 'Operation failed.');
    } finally {
      setLoading(false);
    }
  }

  return (
    <div className="app-shell">
      <header className="header">
        <div>
          <h1>Group 6 — Huffman File Compression</h1>
          <p>C++17 Engine · Python Flask API · React + Vite</p>
        </div>
        <div className={`status-pill ${health?.engineAvailable ? 'ok' : 'err'}`}>
          {health?.engineAvailable ? <CheckCircle2 size={16} /> : <AlertCircle size={16} />}
          <span>
            {health === null
              ? 'Checking C++ engine...'
              : health.engineAvailable
              ? 'C++17 Engine Online'
              : 'Engine Offline'}
          </span>
        </div>
      </header>

      <nav className="tabs">
        <button
          className={`tab-btn ${tab === 'dashboard' ? 'active' : ''}`}
          onClick={() => setTab('dashboard')}
        >
          <LayoutDashboard size={17} /> Dashboard
        </button>
        <button
          className={`tab-btn ${tab === 'compress' ? 'active' : ''}`}
          onClick={() => {
            setTab('compress');
            setError('');
          }}
        >
          <FileArchive size={17} /> Analyze &amp; Compress
        </button>
        <button
          className={`tab-btn ${tab === 'decompress' ? 'active' : ''}`}
          onClick={() => {
            setTab('decompress');
            setError('');
          }}
        >
          <FileCheck2 size={17} /> Decompress &amp; Verify
        </button>
      </nav>

      {error && (
        <div className="alert error">
          <AlertCircle size={18} />
          <span>{error}</span>
        </div>
      )}

      {tab === 'dashboard' && (
        <div>
          <div className="grid-4">
            <div className="stat-box">
              <div className="stat-label">Backend Status</div>
              <div className="stat-value" style={{ color: health?.ok ? 'var(--success)' : 'var(--danger)' }}>
                {health?.ok ? 'Connected' : 'Disconnected'}
              </div>
            </div>
            <div className="stat-box">
              <div className="stat-label">C++17 CLI Engine</div>
              <div className="stat-value" style={{ color: health?.engineAvailable ? 'var(--accent)' : 'var(--danger)' }}>
                {health?.engineAvailable ? 'Ready' : 'Missing'}
              </div>
            </div>
            <div className="stat-box">
              <div className="stat-label">Container Format</div>
              <div className="stat-value mono">HUF6 v1</div>
            </div>
            <div className="stat-box">
              <div className="stat-label">Integrity Check</div>
              <div className="stat-value">CRC-32 IEEE</div>
            </div>
          </div>

          <div className="grid-2">
            <div className="card">
              <h2>System Pipeline</h2>
              <p style={{ color: 'var(--muted)', lineHeight: 1.6 }}>
                Every analysis, compression, tree visualization, binary code table, and CRC-32
                verification is computed directly by the compiled C++17 <code className="mono">huffman_cli</code> engine
                invoked via Flask.
              </p>
              <div className="actions-row">
                <button className="btn btn-primary" onClick={() => setTab('compress')}>
                  <FileArchive size={16} /> Compress a File
                </button>
                <button className="btn btn-secondary" onClick={() => setTab('decompress')}>
                  <FileCheck2 size={16} /> Decompress .huf
                </button>
              </div>
            </div>

            <div className="card">
              <h2>Group 6 Modules</h2>
              <ul style={{ margin: 0, paddingLeft: 18, color: 'var(--muted)', lineHeight: 1.75 }}>
                <li><strong style={{ color: 'var(--text)' }}>Frequency Analysis:</strong> 64 KiB streaming byte counter</li>
                <li><strong style={{ color: 'var(--text)' }}>Huffman Tree:</strong> Deterministic <code className="mono">(frequency, creation_order)</code> min-heap</li>
                <li><strong style={{ color: 'var(--text)' }}>Code Gen &amp; Bit I/O:</strong> MSB-first <code className="mono">BitWriter</code> / <code className="mono">BitReader</code></li>
                <li><strong style={{ color: 'var(--text)' }}>Compression &amp; Decompression:</strong> 28-byte <code className="mono">HUF6</code> header + CRC-32</li>
              </ul>
            </div>
          </div>
        </div>
      )}

      {tab === 'compress' && (
        <div>
          <div className="card">
            <h2>Upload File for Frequency Analysis or Compression</h2>
            <div className={`upload-zone ${selectedFile ? 'has-file' : ''}`}>
              <Upload size={28} style={{ color: 'var(--accent)', marginBottom: 8 }} />
              <div style={{ marginBottom: 10 }}>
                {selectedFile ? (
                  <span>
                    Selected: <strong>{selectedFile.name}</strong> ({formatBytes(selectedFile.size)})
                  </span>
                ) : (
                  <span style={{ color: 'var(--muted)' }}>Choose any text or binary file (up to 64 MB)</span>
                )}
              </div>
              <input
                type="file"
                onChange={(e) => setSelectedFile(e.target.files?.[0] || null)}
              />
            </div>

            <div className="actions-row">
              <button
                className="btn btn-secondary"
                disabled={!selectedFile || loading}
                onClick={() => submitFile('/api/analyze', selectedFile)}
              >
                <Activity size={16} /> {loading ? 'Processing...' : 'Analyze Only'}
              </button>
              <button
                className="btn btn-primary"
                disabled={!selectedFile || loading}
                onClick={() => submitFile('/api/compress', selectedFile)}
              >
                <FileArchive size={16} /> {loading ? 'Compressing...' : 'Compress (.huf)'}
              </button>
              {result?.operation === 'compress' && result.downloadUrl && (
                <a className="btn btn-success" href={result.downloadUrl}>
                  <Download size={16} /> Download {result.outputFilename}
                </a>
              )}
            </div>
          </div>
        </div>
      )}

      {tab === 'decompress' && (
        <div>
          <div className="card">
            <h2>Upload Compressed .huf File</h2>
            <div className={`upload-zone ${decompressFile ? 'has-file' : ''}`}>
              <FileCheck2 size={28} style={{ color: 'var(--accent)', marginBottom: 8 }} />
              <div style={{ marginBottom: 10 }}>
                {decompressFile ? (
                  <span>
                    Selected: <strong>{decompressFile.name}</strong> ({formatBytes(decompressFile.size)})
                  </span>
                ) : (
                  <span style={{ color: 'var(--muted)' }}>Select a .huf file produced by the HUF6 compressor</span>
                )}
              </div>
              <input
                type="file"
                accept=".huf,application/octet-stream"
                onChange={(e) => setDecompressFile(e.target.files?.[0] || null)}
              />
            </div>

            <div className="actions-row">
              <button
                className="btn btn-primary"
                disabled={!decompressFile || loading}
                onClick={() => submitFile('/api/decompress', decompressFile)}
              >
                <ShieldCheck size={16} /> {loading ? 'Decompressing...' : 'Decompress & Verify CRC-32'}
              </button>
              {result?.operation === 'decompress' && result.downloadUrl && (
                <a className="btn btn-success" href={result.downloadUrl}>
                  <Download size={16} /> Download {result.outputFilename}
                </a>
              )}
            </div>
          </div>
        </div>
      )}

      {result && tab !== 'dashboard' && (
        <div>
          {result.operation === 'decompress' && (
            <div className={`alert ${result.checksumOk ? 'success' : 'error'}`}>
              <ShieldCheck size={18} />
              <span>
                CRC-32 Verification: <strong>{result.checksumOk ? 'PASSED' : 'FAILED'}</strong> · Checksum{' '}
                <code className="mono">{result.crc32}</code>
              </span>
            </div>
          )}

          <div className="grid-4">
            <div className="stat-box">
              <div className="stat-label">
                {result.operation === 'decompress' ? 'Restored Size' : 'Original Size'}
              </div>
              <div className="stat-value">
                {formatBytes(
                  result.operation === 'analyze'
                    ? result.fileSizeBytes
                    : result.operation === 'compress'
                    ? result.originalSizeBytes
                    : result.restoredSizeBytes,
                )}
              </div>
            </div>

            {result.operation !== 'analyze' && (
              <div className="stat-box">
                <div className="stat-label">Compressed Size</div>
                <div className="stat-value">{formatBytes(result.compressedSizeBytes)}</div>
              </div>
            )}

            {result.operation === 'compress' && (
              <>
                <div className="stat-box">
                  <div className="stat-label">Space Saved</div>
                  <div className="stat-value" style={{ color: result.spaceSavedPercent >= 0 ? 'var(--success)' : 'var(--warning)' }}>
                    {result.spaceSavedPercent.toFixed(2)}%
                  </div>
                </div>
                <div className="stat-box">
                  <div className="stat-label">CRC-32 / Time</div>
                  <div className="stat-value mono" style={{ fontSize: '1.05rem' }}>
                    {result.crc32} · {result.executionTimeMs.toFixed(2)} ms
                  </div>
                </div>
              </>
            )}

            {result.operation === 'analyze' && (
              <>
                <div className="stat-box">
                  <div className="stat-label">Unique Symbols</div>
                  <div className="stat-value">{result.uniqueSymbols}</div>
                </div>
                <div className="stat-box">
                  <div className="stat-label">Shannon Entropy</div>
                  <div className="stat-value">{result.entropyBitsPerByte.toFixed(3)} b/B</div>
                </div>
              </>
            )}

            {result.operation === 'decompress' && (
              <>
                <div className="stat-box">
                  <div className="stat-label">Unique Symbols</div>
                  <div className="stat-value">{result.uniqueSymbols}</div>
                </div>
                <div className="stat-box">
                  <div className="stat-label">Execution Time</div>
                  <div className="stat-value">{result.executionTimeMs.toFixed(2)} ms</div>
                </div>
              </>
            )}
          </div>

          <HuffmanTreeVisualizer tree={result.tree} />

          <div className="grid-2">
            <FrequencyChart frequencies={result.frequencies} />
            <CodeTableView codeTable={result.codeTable} />
          </div>
        </div>
      )}
    </div>
  );
}
