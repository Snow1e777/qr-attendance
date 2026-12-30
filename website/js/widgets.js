import { $, api, icon, modal, toast } from './ui.js';
import { charts } from './charts.js';

const names = {trend:'Attendance trend', status:'Status breakdown'};

export function dashboardWidgets(data) {
  const panel = $('#dashboard-charts');
  const settings = $('#widgets');
  let visible = data.widgets === 'none' ? [] : data.widgets.split(',');
  let saving = false;

  async function save(next) {
    if (saving) return;
    saving = settings.disabled = true;
    try {
      await api('/api/widgets', {widgets:next.join(',') || 'none'});
      visible = next;
      render();
    } finally { saving = settings.disabled = false; }
  }

  function render() {
    panel.innerHTML = visible.length ? charts(data.lessons, visible) : '';
    for (const card of panel.querySelectorAll('.chart')) {
      const key = card.dataset.widget;
      const title = names[key];
      card.insertAdjacentHTML('afterbegin', `<div class="widget-controls">
        ${visible.length > 1 ? `<button class="plain square" title="Swap charts" aria-label="Swap charts">${icon('refresh-cw',16)}</button>` : ''}
        <button class="plain square" data-hide title="Hide ${title}" aria-label="Hide ${title}">${icon('eye-off',17)}</button>
      </div>`);
      card.querySelector('.widget-controls').onclick = async event => {
        const button = event.target.closest('button');
        if (!button || saving) return;
        try {
          if (button.hasAttribute('data-hide')) {
            const remaining = visible.filter(id => id !== key);
            await save(remaining);
            toast('Chart hidden. Open Widgets to show it again.');
          } else {
            const reversed = visible.slice().reverse();
            await save(reversed);
          }
        } catch (problem) {
          toast(problem.message, true);
        }
      };
    }
  }

  settings.onclick = () => {
    const order = visible.slice();
    for (const key of Object.keys(names)) {
      if (!order.includes(key)) order.push(key);
    }
    modal('Dashboard widgets', `<p>Choose the charts to show on your dashboard.</p>
      <div id="widget-list">${order.map(key => `<label class="tick">
        <input type="checkbox" value="${key}" ${visible.includes(key) ? 'checked' : ''}>
        ${icon(key === 'trend' ? 'chart-no-axes-combined' : 'chart-pie')} ${names[key]}</label>`).join('')}</div>
      <button type="button" class="btn" id="swap">${icon('refresh-cw',16)} Swap order</button>`,
      'Save layout', () => save(Array.from(document.querySelectorAll('#widget-list input:checked'), el => el.value)));
    const list = $('#widget-list');
    $('#swap').onclick = () => list.append(list.firstElementChild);
  };
  render();
}
