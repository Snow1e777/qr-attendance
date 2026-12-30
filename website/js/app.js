import { $, esc, icon, avatar, api, submit, toast, empty } from './ui.js';
import { professor } from './professor.js';
import { student } from './student.js';

const root = $('#app');
const brand = `<a href="/" class="brand"><img src="/logo.svg" alt="" width="36" height="36">QR Attendance</a>`;
const themeButton = '<button class="plain theme" aria-label="Toggle theme"></button>';
const query = new URLSearchParams(location.search);
const scan = location.pathname.match(/^\/checkin\/(\d+)$/);
const code = scan ? scan[1] + '.' + (query.get('qr') || '') : '';
// Retain the scanned token only in this page's memory, including during sign-in.
if (scan) history.replaceState(null, '', '/');

let dark = localStorage.theme === 'dark';
function theme() {
  document.documentElement.dataset.theme = dark ? 'dark' : 'light';
  document.querySelectorAll('.theme').forEach(button => {
    const label = dark ? 'Light mode' : 'Dark mode';
    button.title = button.ariaLabel = label;
    button.innerHTML = icon(dark ? 'sun' : 'moon', 19) + `<span>${label}</span>`;
    button.onclick = () => {
      dark = !dark;
      localStorage.theme = dark ? 'dark' : 'light';
      theme();
    };
  });
}
theme();

function signIn(mode, workspace) {
  const setup = mode === 'setup';
  const activation = mode === 'activate';
  const registering = setup || activation;
  root.replaceChildren($('#login').content.cloneNode(true));
  $('.entry header').innerHTML = brand + themeButton;
  theme();

  const form = $('form');
  const fields = form.elements;
  function showField(input) {
    input.disabled = false;
    input.closest('label').hidden = false;
  }

  let title = 'Sign in';
  let hint = mode === 'student' ? 'Check in and view your attendance.' : 'Manage sessions and review attendance.';
  if (code && mode === 'student') hint = 'Sign in to confirm your attendance.';
  if (setup) {
    title = 'Create professor account';
    hint = 'Enter the setup code from the server window.';
    showField(fields.namedItem('name'));
    $('#code-label').textContent = 'Setup code';
  }
  if (activation) {
    title = 'Activate your account';
    hint = 'Use the private code from your professor.';
    showField(fields.number);
  }
  if (registering) {
    showField(fields.code);
    fields.username.maxLength = 64;
    fields.username.placeholder = 'Choose a username';
    fields.password.autocomplete = 'new-password';
    fields.password.placeholder = 'At least 8 characters';
    $('#password-label').textContent = 'Create password';
  }
  $('h1').textContent = title;
  document.title = title + ' · QR Attendance';
  $('#prompt').textContent = hint;
  $('[type=submit]').innerHTML = (activation ? 'Activate account' : title) + icon('arrow-right');
  $('.tabs').hidden = registering;
  for (const button of document.querySelectorAll('.tabs button')) {
    const role = button.dataset.role;
    button.setAttribute('aria-pressed', role === mode);
    button.innerHTML = icon(role === 'student' ? 'graduation-cap' : 'presentation') + button.textContent;
    button.onclick = () => signIn(role, workspace);
  }
  const showExample = mode === 'professor' ? workspace.demo : workspace.demoStudent;
  if (showExample && !registering) {
    const password = mode === 'professor' ? 'Teach2026!' : 'Learn2026!';
    $('.demo').hidden = false;
    $('#sample').textContent = mode + ' / ' + password;
    $('#fill').onclick = () => {
      fields.username.value = mode;
      fields.password.value = password;
      $('[type=submit]').focus();
    };
  }
  if (mode === 'student' || activation) {
    $('.auth-foot').hidden = false;
    $('.auth-foot span').textContent = activation ? 'Already activated?' : 'First time here?';
    $('.auth-foot button').textContent = activation ? 'Sign in' : 'Activate account';
    $('.auth-foot button').onclick = () => signIn(activation ? 'student' : 'activate', workspace);
  }
  $('#show').innerHTML = icon('eye');
  $('#show').onclick = () => {
    const visible = fields.password.type === 'password';
    fields.password.type = visible ? 'text' : 'password';
    $('#show').ariaLabel = visible ? 'Hide password' : 'Show password';
    $('#show').innerHTML = icon(visible ? 'eye-off' : 'eye');
  };
  submit(form, async values => {
    const action = registering ? mode : 'login';
    await api('/api/' + action, {...values, role:mode});
    await start(true);
  });
}

function shell(user) {
  const isProfessor = user.role === 'professor';
  const links = isProfessor ? [
    ['/professor', 'layout-dashboard', 'Dashboard'], ['/lessons', 'calendar-days', 'Sessions'],
    ['/students', 'users-round', 'Students'], ['/groups', 'layers', 'Groups'], ['/reports', 'chart-column', 'Reports']
  ] : [['/student', 'qr-code', 'Check in'], ['/history', 'calendar-days', 'My history']];
  const active = location.pathname.startsWith('/lesson/') ? '/lessons' : location.pathname;
  root.innerHTML = `<div class="layout ${user.role}">
    <aside>${brand}
      <nav aria-label="Main">${links.map(([href, symbol, label]) => `<a href="${href}" ${active === href ? 'aria-current="page"' : ''}>
        ${icon(symbol,20)}${label}</a>`).join('')}</nav>
      <div class="tools">${themeButton}
        <div class="account">${avatar(user.name)}<div><strong>${esc(user.name)}</strong>
          <small>${isProfessor ? 'Professor' : esc(user.number)}</small></div>
          <button id="logout" class="plain square" title="Sign out" aria-label="Sign out">${icon('log-out')}</button>
        </div>
      </div>
    </aside>
    <main id="main"></main>
  </div>`;
  theme();
  $('#logout').onclick = async () => {
    try {
      await api('/api/logout', {});
      location.replace('/' + (isProfessor ? '#professor' : '#student'));
    } catch (error) {
      toast(error.message, true);
    }
  };
}

async function start(afterLogin = false) {
  try {
    const user = await api('/api/me');
    if (user.setup) return signIn('setup', user);
    const path = location.pathname;
    const studentPage = path === '/student' || path === '/history';
    if (user.role === 'guest') {
      if (code || studentPage || location.hash === '#student') return signIn('student', user);
      return signIn('professor', user);
    }

    // Сервер определяет роль. После входа показываем страницу этой роли.
    const isProfessor = user.role === 'professor';
    const home = isProfessor ? '/professor' : '/student';
    const wrongPage = isProfessor ? studentPage : !studentPage;
    if (afterLogin || wrongPage || path === '/' || path === '/index.html') {
      history.replaceState(null, '', home);
    }
    shell(user);
    if (isProfessor) {
      await professor();
      if (code) toast('Use a student account to check in.', true);
    } else await student(user, code);
  } catch (error) {
    const target = $('#main') || root;
    target.innerHTML = `<div class="loading">${empty('Unable to open this page', error.message, 'circle-alert')}
      <button id="retry" class="btn">Try again</button></div>`;
    $('#retry').onclick = () => start();
  }
}

// Never restore a previous user's screen from the browser's back/forward cache.
window.onpageshow = event => { if (event.persisted) location.reload(); };
start();
