import { useMemo, useState } from 'react';

export default function FrequencyChart({ frequencies }) {
  const [sortBy, setSortBy] = useState('frequency');
  const [showAll, setShowAll] = useState(false);

  const items = useMemo(() => {
    if (!frequencies || frequencies.length === 0) return [];
    const copy = [...frequencies];
    if (sortBy === 'frequency') {
      copy.sort((a, b) => b.frequency - a.frequency || a.byte - b.byte);
    } else {
      copy.sort((a, b) => a.byte - b.byte);
    }
    return showAll ? copy : copy.slice(0, 24);
  }, [frequencies, sortBy, showAll]);

  const maxFreq = useMemo(
    () => items.reduce((m, item) => Math.max(m, item.frequency), 1),
    [items],
  );

  if (!frequencies || frequencies.length === 0) {
    return (
      <div className="card">
        <h3>Frequency Analysis</h3>
        <p style={{ color: 'var(--muted)' }}>No byte frequencies (empty input).</p>
      </div>
    );
  }

  return (
    <div className="card">
      <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', flexWrap: 'wrap', gap: 10, marginBottom: 14 }}>
        <h3 style={{ margin: 0 }}>Frequency Analysis ({frequencies.length} unique bytes)</h3>
        <div style={{ display: 'flex', gap: 8 }}>
          <button
            className="btn btn-secondary"
            style={{ padding: '6px 10px', fontSize: '0.82rem' }}
            onClick={() => setSortBy(sortBy === 'frequency' ? 'byte' : 'frequency')}
          >
            Sort: {sortBy === 'frequency' ? 'Highest Frequency' : 'Byte Value'}
          </button>
          {frequencies.length > 24 && (
            <button
              className="btn btn-secondary"
              style={{ padding: '6px 10px', fontSize: '0.82rem' }}
              onClick={() => setShowAll(!showAll)}
            >
              {showAll ? 'Show Top 24' : `Show All (${frequencies.length})`}
            </button>
          )}
        </div>
      </div>

      <div style={{ maxHeight: 360, overflowY: 'auto', paddingRight: 6 }}>
        {items.map((item) => {
          const widthPct = Math.max(2, (item.frequency / maxFreq) * 100);
          return (
            <div className="bar-row" key={item.byte}>
              <div className="mono" title={`Byte ${item.byte} (${item.hex})`}>
                {item.label} <span style={{ color: 'var(--muted)', fontSize: '0.75rem' }}>{item.hex}</span>
              </div>
              <div className="bar-track">
                <div className="bar-fill" style={{ width: `${widthPct}%` }} />
              </div>
              <div className="mono" style={{ textAlign: 'right', fontSize: '0.82rem' }}>
                {item.frequency.toLocaleString()} ({item.percentage.toFixed(1)}%)
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
}
