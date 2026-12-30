import { esc, day, icon, statuses, tones, empty } from './ui.js';

export function metric(title, value, symbol, color, href = '') {
  const tag = href ? 'a' : 'div';
  return `<${tag} class="metric card" ${href ? 'href="'+href+'"' : ''}>
    <span class="tile ${color}">${icon(symbol,22)}</span><div><span>${title}</span><strong>${value}</strong></div>
  </${tag}>`;
}

export function totals(sessions) {
  const counts = {present:0, absent:0, late:0, excused:0, notMarked:0, total:0};
  for (const session of sessions) {
    for (const key of Object.keys(counts)) counts[key] += session[key];
  }
  return counts;
}

// Only final attendance decisions count. Late arrivals attended the session.
export function rate(counts) {
  // Урок и история уже посчитаны в C++. Фильтры отчёта работают в браузере.
  if (counts.rate === -1) return null;
  if (typeof counts.rate === 'number') return counts.rate;
  const attended = counts.present + counts.late;
  const decided = attended + counts.absent;
  if (decided === 0) return null;
  return Math.round(100 * attended / decided);
}

export function percent(counts) {
  const value = rate(counts);
  if (value === null) return '—';
  return value + '%';
}

export function breakdown(counts) {
  const values = [counts.present, counts.late, counts.absent, counts.excused, counts.notMarked];
  let sum = 0;
  const slices = values.map((value, i) => {
    const start = sum;
    sum += value * 100 / counts.total;
    return `var(--${tones[i]}) ${start}% ${sum}%`;
  });
  const wheel = counts.total ? 'conic-gradient(' + slices.join(',') + ')' : 'var(--border)';
  return `<div class="distribution">
    <div class="ring" style="background:${wheel}"><div><strong>${counts.total}</strong><small>Records</small></div></div>
    <div class="legend">${values.map((value,i) =>
      `<div><i style="background:var(--${tones[i]})"></i>${statuses[i]}<strong>${value}</strong></div>`).join('')}</div>
  </div>`;
}

function trend(sessions) {
  const points = sessions.filter(s => s.closed && rate(s) !== null)
    .sort((a,b) => a.date.localeCompare(b.date) || a.id-b.id).slice(-8);
  if (!points.length) return empty('No rates to show yet', 'Attendance appears here after a session closes.', 'chart-no-axes-combined');
  const peak = Math.max(...points.map(rate));
  const ceiling = [20, 40, 60, 80, 100].find(max => peak <= max);
  const x = i => points.length === 1 ? 50 : i * 100 / (points.length - 1);
  const y = s => 100 - rate(s) * 100 / ceiling;
  const line = points.map((s, i) => `${x(i)},${y(s)}`).join(' ');
  return `<div class="plot">
    ${[0,1,2,3,4].map(t => `<div class="axis" style="top:${t*25}%"><span>${Math.round(ceiling*(4-t)/4)}%</span></div>`).join('')}
    <svg viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true">
      <defs><linearGradient id="tint" x1="0" x2="0" y1="0" y2="1">
        <stop stop-color="currentColor" stop-opacity=".21"/><stop offset="1" stop-color="currentColor" stop-opacity=".015"/>
      </linearGradient></defs>
      ${points.length > 1 ? `<polygon points="0,100 ${line} 100,100" fill="url(#tint)"/>
        <polyline points="${line}" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linejoin="round" vector-effect="non-scaling-stroke"/>` : ''}
    </svg>
    ${points.map((s,i) => `<a class="point" style="left:${x(i)}%;top:${y(s)}%" href="/lesson/${s.id}"
      aria-label="${esc(s.subject)}, ${day(s.date)}, ${percent(s)}">
      <span>${esc(s.subject)} · ${percent(s)}</span></a>
      <small class="${i%2 && points.length>5 && i!==points.length-1 ? 'sparse' : ''}" style="left:${x(i)}%">${day(s.date,{month:'short',day:'numeric'})}</small>`).join('')}
  </div>`;
}

export function charts(sessions, order = ['trend','status']) {
  const render = {
    trend: () => `<section class="card chart" data-widget="trend"><h2>Attendance trend</h2>
      <p>Recent completed sessions</p>${trend(sessions)}</section>`,
    status: () => `<section class="card chart" data-widget="status"><h2>Status breakdown</h2>
      <p>Attendance by student and session</p>${breakdown(totals(sessions))}</section>`
  };
  return `<div class="charts">${order.map(key => render[key]()).join('')}</div>`;
}
