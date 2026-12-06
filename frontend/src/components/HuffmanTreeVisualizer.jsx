import { useMemo, useState } from 'react';
import { ZoomIn, ZoomOut, RotateCcw } from 'lucide-react';

function layoutTree(tree) {
  if (!tree || tree.rootId === null || !tree.nodes || tree.nodes.length === 0) {
    return { positions: new Map(), width: 400, height: 180 };
  }

  const nodeMap = new Map(tree.nodes.map((n) => [n.id, n]));
  const xCoords = new Map();
  let leafIndex = 0;
  const xStep = 74;
  const yStep = 86;

  function assignX(nodeId) {
    const node = nodeMap.get(nodeId);
    if (!node) return 0;
    if (node.leftId === null && node.rightId === null) {
      const x = leafIndex * xStep + 56;
      leafIndex += 1;
      xCoords.set(nodeId, x);
      return x;
    }
    const lx = node.leftId !== null ? assignX(node.leftId) : null;
    const rx = node.rightId !== null ? assignX(node.rightId) : null;
    let x = 56;
    if (lx !== null && rx !== null) x = (lx + rx) / 2;
    else if (lx !== null) x = lx;
    else if (rx !== null) x = rx;
    xCoords.set(nodeId, x);
    return x;
  }

  assignX(tree.rootId);

  const positions = new Map();
  let maxX = 0;
  let maxY = 0;
  for (const node of tree.nodes) {
    const x = xCoords.get(node.id) ?? 56;
    const y = node.depth * yStep + 48;
    positions.set(node.id, { x, y, node });
    if (x > maxX) maxX = x;
    if (y > maxY) maxY = y;
  }

  return {
    positions,
    width: Math.max(520, maxX + 70),
    height: Math.max(240, maxY + 70),
  };
}

export default function HuffmanTreeVisualizer({ tree }) {
  const [zoom, setZoom] = useState(1);
  const [selectedId, setSelectedId] = useState(null);

  const { positions, width, height } = useMemo(() => layoutTree(tree), [tree]);

  const highlightedIds = useMemo(() => {
    const set = new Set();
    if (selectedId === null || !tree?.nodes) return set;
    const nodeMap = new Map(tree.nodes.map((n) => [n.id, n]));
    let cur = nodeMap.get(selectedId);
    while (cur) {
      set.add(cur.id);
      cur = cur.parentId !== null ? nodeMap.get(cur.parentId) : null;
    }
    return set;
  }, [selectedId, tree]);

  const selectedNode = useMemo(() => {
    if (selectedId === null || !tree?.nodes) return null;
    return tree.nodes.find((n) => n.id === selectedId) ?? null;
  }, [selectedId, tree]);

  if (!tree || tree.rootId === null || tree.totalNodes === 0) {
    return (
      <div className="card">
        <h3>Interactive Huffman Tree Visualization</h3>
        <p style={{ color: 'var(--muted)' }}>No tree available (empty file).</p>
      </div>
    );
  }

  const tooLargeForSvg = tree.totalNodes > 520;

  return (
    <div className="card">
      <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', flexWrap: 'wrap', gap: 10, marginBottom: 12 }}>
        <div>
          <h3 style={{ margin: 0 }}>Interactive Huffman Tree Visualization</h3>
          <span style={{ fontSize: '0.84rem', color: 'var(--muted)' }}>
            {tree.totalNodes} nodes · {tree.leafCount} leaves · height {tree.height} · click any node to inspect path
          </span>
        </div>
        <div style={{ display: 'flex', gap: 8 }}>
          <button className="btn btn-secondary" style={{ padding: '6px 10px' }} onClick={() => setZoom((z) => Math.max(0.4, +(z - 0.15).toFixed(2)))}>
            <ZoomOut size={16} />
          </button>
          <button className="btn btn-secondary" style={{ padding: '6px 10px' }} onClick={() => setZoom(1)}>
            <RotateCcw size={16} />
          </button>
          <button className="btn btn-secondary" style={{ padding: '6px 10px' }} onClick={() => setZoom((z) => Math.min(2.2, +(z + 0.15).toFixed(2)))}>
            <ZoomIn size={16} />
          </button>
        </div>
      </div>

      {tooLargeForSvg ? (
        <p style={{ color: 'var(--warning)' }}>
          Tree has {tree.totalNodes} nodes; SVG rendering is skipped above 520 nodes for browser responsiveness. Use the Binary Code Table to inspect all codes.
        </p>
      ) : (
        <div className="tree-viewport">
          <svg
            width={width * zoom}
            height={height * zoom}
            viewBox={`0 0 ${width} ${height}`}
          >
            {tree.edges.map((edge) => {
              const from = positions.get(edge.fromId);
              const to = positions.get(edge.toId);
              if (!from || !to) return null;
              const active = highlightedIds.has(edge.fromId) && highlightedIds.has(edge.toId);
              const mx = (from.x + to.x) / 2;
              const my = (from.y + to.y) / 2;
              return (
                <g key={`${edge.fromId}-${edge.toId}`}>
                  <line
                    x1={from.x}
                    y1={from.y}
                    x2={to.x}
                    y2={to.y}
                    stroke={active ? '#38bdf8' : '#475569'}
                    strokeWidth={active ? 2.8 : 1.6}
                  />
                  <rect x={mx - 9} y={my - 9} width={18} height={18} rx={4} fill="#0f172a" stroke="#334155" />
                  <text
                    x={mx}
                    y={my + 4}
                    textAnchor="middle"
                    fontSize="11"
                    fontWeight="700"
                    fill={edge.bit === '0' ? '#7dd3fc' : '#fcd34d'}
                  >
                    {edge.bit}
                  </text>
                </g>
              );
            })}

            {tree.nodes.map((node) => {
              const pos = positions.get(node.id);
              if (!pos) return null;
              const isSelected = node.id === selectedId;
              const inPath = highlightedIds.has(node.id);
              const fill = node.isLeaf
                ? (isSelected ? '#0284c7' : '#0f766e')
                : (isSelected ? '#0284c7' : '#1e293b');
              const stroke = inPath ? '#38bdf8' : (node.isLeaf ? '#2dd4bf' : '#64748b');

              return (
                <g
                  key={node.id}
                  style={{ cursor: 'pointer' }}
                  onClick={() => setSelectedId(node.id)}
                >
                  <circle
                    cx={pos.x}
                    cy={pos.y}
                    r={node.isLeaf ? 22 : 19}
                    fill={fill}
                    stroke={stroke}
                    strokeWidth={isSelected ? 3 : 2}
                  />
                  <text
                    x={pos.x}
                    y={pos.y - 2}
                    textAnchor="middle"
                    fontSize="11"
                    fontWeight="700"
                    fill="#f8fafc"
                  >
                    {node.isLeaf ? node.label : node.frequency}
                  </text>
                  {node.isLeaf && (
                    <text
                      x={pos.x}
                      y={pos.y + 11}
                      textAnchor="middle"
                      fontSize="9.5"
                      fill="#cbd5e1"
                    >
                      {node.frequency}
                    </text>
                  )}
                </g>
              );
            })}
          </svg>
        </div>
      )}

      {selectedNode && (
        <div
          style={{
            marginTop: 12,
            padding: '10px 14px',
            borderRadius: 10,
            background: 'var(--surface-alt)',
            border: '1px solid var(--border)',
            display: 'flex',
            flexWrap: 'wrap',
            gap: 16,
            fontSize: '0.88rem',
          }}
        >
          <span><strong>Node #{selectedNode.id}</strong> ({selectedNode.isLeaf ? 'Leaf' : 'Internal'})</span>
          <span>Label: <code className="mono">{selectedNode.label}</code></span>
          <span>Frequency: <code className="mono">{selectedNode.frequency.toLocaleString()}</code></span>
          <span>Depth: <code className="mono">{selectedNode.depth}</code></span>
          <span>Path Code: <code className="mono" style={{ color: 'var(--accent)' }}>{selectedNode.code || '(root)'}</code></span>
        </div>
      )}
    </div>
  );
}
