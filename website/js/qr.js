import { $, esc, icon, copy } from './ui.js';

export function qrPanel(current) {
  return `<section class="card qr-panel" id="qr-panel">
      <div class="qr-title"><h2>Session QR</h2>
        <button id="present" class="btn">${icon('maximize',16)} Fullscreen</button>
      </div>
      <div class="stage-title"><h1>${esc(current.subject)}</h1><p>${esc(current.group)} · Scan to check in</p></div>
      <div class="qr-image"><img hidden alt="Scan to check in" id="qr"><span id="qr-message">Loading QR…</span></div>
      <div class="rotation">${icon('refresh-cw',15)} <span id="rotation"></span></div>
      <div id="project-code"></div>
      <div class="copy"><input readonly id="session-code" aria-label="Session code">
        <button class="btn" id="copy-code" disabled>${icon('copy',16)} Copy</button>
      </div>
      <p class="hint" id="phone-url" hidden></p>
      <p class="hint" id="local-only" hidden>Local mode. Enter this code in a second browser, or set a network address to use a phone.</p>
    </section>`;
}

// показываем код с сервера
export function displayQR(path, endsAt) {
  let imageURL, rotateAt = 0, ended = false;
  const panel = $('#qr-panel');
  const present = $('#present');
  // разворачиваем картинку на весь экран
  function stage(open) {
    if (ended && !open) return location.reload();
    panel.classList.toggle('stage', open);
    present.innerHTML = open ? icon('minimize',16) + ' Exit fullscreen' : icon('maximize',16) + ' Fullscreen';
    document.body.classList.toggle('presenting', open);
    document.querySelectorAll('aside, .heading, .back, .status-counts, .list').forEach(el => el.inert = open);
  }
  present.onclick = async () => {
    const open = !panel.classList.contains('stage');
    stage(open);
    if (open) {
      try { await panel.requestFullscreen?.(); } catch { /* оставляем обычный режим показа */ }
    } else if (document.fullscreenElement) await document.exitFullscreen();
  };
  document.onfullscreenchange = () => stage(Boolean(document.fullscreenElement));
  document.onkeydown = event => {
    if (event.key === 'Escape' && panel.classList.contains('stage')) stage(false);
  };
  $('#copy-code').onclick = () => copy($('#session-code').value, $('#copy-code'));

  // скрываем список до выхода из показа
  function finish() {
    if (!panel.classList.contains('stage')) return location.reload();
    ended = true;
    clearInterval(timer);
    if (imageURL) URL.revokeObjectURL(imageURL);
    $('#qr').hidden = true;
    $('#qr-message').hidden = false;
    $('#qr-message').textContent = 'Check-in has ended';
    $('.stage-title p').hidden = true;
    $('.rotation').hidden = true;
    $('#session-code').value = '';
    $('#project-code').textContent = '';
  }
  async function refreshQR() {
    if (ended) return;
    let delay = 3000;
    try {
      const response = await fetch(path + '/qr.png');
      if ([401,403,410].includes(response.status)) return finish();
      if (!response.ok) throw new Error();
      const blob = await response.blob();
      if (ended) return;
      if (imageURL) URL.revokeObjectURL(imageURL);
      imageURL = URL.createObjectURL(blob);
      $('#qr').src = imageURL;
      $('#qr').hidden = false;
      $('#qr-message').hidden = true;
      const manualCode = response.headers.get('X-Manual-Code');
      $('#session-code').value = manualCode;
      $('#project-code').textContent = manualCode;
      $('#copy-code').disabled = false;
      const phone = response.headers.get('X-Student-URL');
      $('#phone-url').hidden = !phone;
      if (phone) $('#phone-url').textContent = 'Student check-in · ' + phone;
      $('#local-only').hidden = !response.headers.get('X-QR-Local');
      delay = Number(response.headers.get('X-QR-Refresh-Ms'));
      rotateAt = Date.now() + delay;
      tick();
    } catch {
      $('#qr').hidden = true;
      $('#qr-message').hidden = false;
      $('#qr-message').textContent = 'Reconnecting…';
      $('#copy-code').disabled = true;
      $('#session-code').value = '';
      $('#project-code').textContent = '';
      rotateAt = 0;
    }
    setTimeout(refreshQR, delay + 80); // даём серверу время обновить код
  }
  function tick() {
    if (ended) return;
    const seconds = Math.max(0, Math.ceil((rotateAt - Date.now())/1000));
    $('#rotation').textContent = seconds ? 'New code in ' + seconds + 's' : 'Refreshing code…';
    const remaining = Math.ceil((endsAt*1000 - Date.now())/60000);
    $('#session-time').textContent = endsAt ? Math.max(0,remaining) + ' min remaining' : 'Live';
  }
  const timer = setInterval(tick, 1000);
  tick();
  refreshQR();
  return finish;
}
