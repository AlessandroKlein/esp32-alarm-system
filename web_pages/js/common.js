// Funciones compartidas para autenticación y API
const TOKEN_KEY = 'alarm_token';

function apiHeaders() {
  const token = localStorage.getItem(TOKEN_KEY) || sessionStorage.getItem(TOKEN_KEY) || '';
  return {
    'Content-Type': 'application/json',
    'Authorization': 'Bearer ' + token
  };
}

async function fetchJSON(url, opts = {}) {
  const res = await fetch(url, {
    ...opts,
    headers: { ...apiHeaders(), ...opts.headers }
  });
  if (res.status === 401) {
    clearToken();
    if (!location.pathname.endsWith('/login')) {
      location.href = '/login';
    }
    return null;
  }
  if (!res.ok) throw new Error(await res.text());
  return res.json();
}

function getToken() {
  return localStorage.getItem(TOKEN_KEY) || sessionStorage.getItem(TOKEN_KEY) || '';
}

function setToken(token, remember = true) {
  if (remember) localStorage.setItem(TOKEN_KEY, token);
  else sessionStorage.setItem(TOKEN_KEY, token);
}

function clearToken() {
  localStorage.removeItem(TOKEN_KEY);
  sessionStorage.removeItem(TOKEN_KEY);
}

function requireAuth() {
  if (!getToken() && !location.pathname.endsWith('/login')) {
    location.href = '/login';
    return false;
  }
  return true;
}

function showToast(msg) {
  let t = document.getElementById('toast');
  if (!t) {
    t = document.createElement('div');
    t.id = 'toast';
    t.style.cssText = 'position:fixed;bottom:80px;left:50%;transform:translateX(-50%);background:rgba(30,30,30,.9);color:#fff;padding:12px 20px;border-radius:10px;font-size:14px;box-shadow:0 4px 12px rgba(0,0,0,.1);opacity:0;pointer-events:none;transition:.2s ease;z-index:200';
    document.body.appendChild(t);
  }
  t.textContent = msg;
  t.classList.add('show');
  setTimeout(() => t.classList.remove('show'), 3000);
}

function $(id) { return document.getElementById(id); }

function fmtTime(iso) { if (!iso) return '--'; return new Date(iso).toLocaleTimeString('es-ES', { hour: '2-digit', minute: '2-digit' }); }
function fmtDateTime(iso) { if (!iso) return '--'; return new Date(iso).toLocaleString('es-ES', { day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' }); }

// Export for module-like usage
window.AlarmCommon = { apiHeaders, fetchJSON, getToken, setToken, clearToken, requireAuth, showToast, $, fmtTime, fmtDateTime };