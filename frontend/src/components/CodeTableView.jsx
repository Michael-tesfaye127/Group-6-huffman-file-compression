import { useMemo, useState } from 'react';

export default function CodeTableView({ codeTable }) {
  const [query, setQuery] = useState('');

  const filtered = useMemo(() => {
    if (!codeTable) return [];
    const q = query.trim().toLowerCase();
    const list = q
      ? codeTable.filter(
          (row) =>
            row.label.toLowerCase().includes(q) ||
            row.hex.toLowerCase().includes(q) ||
            row.code.includes(q) ||
            String(row.byte).includes(q),
        )
      : codeTable;
    return [...list].sort((a, b) => a.bitLength - b.bitLength || a.byte - b.byte);
  }, [codeTable, query]);

  if (!codeTable || codeTable.length === 0) {
    return (
      <div className="card">
        <h3>Binary Huffman Code Table</h3>
        <p style={{ color: 'var(--muted)' }}>No codes generated (empty input).</p>
      </div>
    );
  }

  return (
    <div className="card">
      <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', flexWrap: 'wrap', gap: 10, marginBottom: 12 }}>
        <h3 style={{ margin: 0 }}>Binary Huffman Code Table ({codeTable.length} symbols)</h3>
        <input
          type="text"
          placeholder="Filter symbol, hex, or code..."
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          style={{
            padding: '7px 12px',
            borderRadius: 8,
            border: '1px solid var(--border)',
            background: 'var(--surface-alt)',
            color: 'var(--text)',
            fontSize: '0.88rem',
          }}
        />
      </div>

      <div className="table-wrap">
        <table>
          <thead>
            <tr>
              <th>Symbol</th>
              <th>Byte (Dec / Hex)</th>
              <th>Frequency</th>
              <th>Huffman Code</th>
              <th>Bits</th>
            </tr>
          </thead>
          <tbody>
            {filtered.map((row) => (
              <tr key={row.byte}>
                <td className="mono">{row.label}</td>
                <td className="mono" style={{ color: 'var(--muted)' }}>
                  {row.byte} / {row.hex}
                </td>
                <td className="mono">{row.frequency.toLocaleString()}</td>
                <td className="mono" style={{ color: 'var(--accent)', wordBreak: 'break-all' }}>
                  {row.code}
                </td>
                <td className="mono">{row.bitLength}</td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}
