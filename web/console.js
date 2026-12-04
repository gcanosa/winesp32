// Winamp ESP32 Web Console. Talks to the REST API in components/web_server/web.cpp; dev is polled every second.
'use strict';
const $ = id => document.getElementById(id);
const esc = s => String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);

async function api(path, body, method) {
  const opts = body === undefined ? { method: method || 'GET' } : {
    method: method || 'POST', body: typeof body === 'string' ? body : JSON.stringify(body),
    headers: { 'Content-Type': typeof body === 'string' ? 'text/plain' : 'application/json' },
  };
  const r = await fetch(path, opts);
  const j = await r.json().catch(() => ({}));
  if (!r.ok && !j.error) j.error = 'HTTP ' + r.status;
  return j;
}
const clock = ms => {
  const s = Math.floor(ms / 1000), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, ss = String(s % 60).padStart(2, '0');
  return h ? `${h}:${String(m).padStart(2, '0')}:${ss}` : `${String(m).padStart(2, '0')}:${ss}`;
};
const row = (num, name, meta, extra = '', cls = '') =>
  `<div class="row ${cls}">${num ? `<span class="num">${num}.</span>` : ''}<span class="name">${esc(name)}</span><span class="meta">${meta}</span>${extra}</div>`;

// ------------------------------------------------------------------------------------------------- tabs
let tab = 'player';
$('tabs').onclick = e => {
  const b = e.target.closest('[data-tab]');
  if (!b) return;
  tab = b.dataset.tab;
  document.querySelectorAll('#tabs .btn').forEach(x => x.classList.toggle('on', x === b));
  document.querySelectorAll('section').forEach(s => s.classList.toggle('show', s.id === tab));
  ({ player: loadEq, stations: loadStations, podcasts: loadPodcasts, weather: loadWeather, news: loadNews, system: loadSettings })[tab]?.();
};

// ----------------------------------------------------------------------------------------------- player
let dev = {}, shownRev = -1;
const player = body => api('/api/player', body).then(poll);
document.querySelectorAll('[data-cmd]').forEach(b => b.onclick = () => player({ cmd: b.dataset.cmd }));
document.querySelectorAll('[data-skip]').forEach(b => b.onclick = () => player({ cmd: 'skip', value: +b.dataset.skip }));
let volTimer;
$('vol').oninput = e => {
  $('volv').textContent = e.target.value;
  e.target.style.setProperty('--p', e.target.value + '%');
  clearTimeout(volTimer);
  volTimer = setTimeout(() => player({ cmd: 'volume', value: +e.target.value }), 150);
};
$('playUrlBtn').onclick = () => $('playUrl').value && player({ cmd: 'url', url: $('playUrl').value.trim() });

// ---------------------------------------------------------------------------------------------- equalizer
// Same presets as app::EQ_PRESETS; changes go to /api/settings (eq_on, eq_preamp, eq_bands) and apply live.
const EQF = ['60', '170', '310', '600', '1K', '3K', '6K', '12K', '14K', '16K'];
const EQP = { Flat: [0, [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]], Rock: [-3, [5, 3, -2, -4, -1, 2, 5, 6, 6, 6]], Pop: [-2, [-1, 2, 4, 5, 3, 0, -1, -1, -1, -1]],
  Jazz: [-2, [3, 2, 0, 2, -1, -1, 0, 2, 3, 3]], Classical: [0, [0, 0, 0, 0, 0, 0, -4, -4, -4, -6]], Dance: [-4, [7, 5, 2, 0, 0, -3, -4, -4, 0, 0]],
  Bass: [-5, [8, 7, 5, 2, 0, 0, 0, 0, 0, 0]], Treble: [-5, [-6, -6, -6, -2, 1, 5, 8, 9, 9, 9]], Speech: [-1, [-6, -4, 0, 3, 4, 4, 2, 0, -2, -4]],
  Loudness: [-5, [6, 4, 0, 0, -2, 0, -1, 4, 6, 6]] };
let eq = { on: false, preamp: 0, bands: Array(10).fill(0) }, eqTimer;
$('eqGrid').innerHTML = ['PREAMP', ...EQF].map((f, i) => `<div class="col ${i ? '' : 'pre'}"><input type="range" class="eq-range" min="-12" max="12" data-eq="${i - 1}"><span>${f}</span></div>`).join('');
$('eqPreset').innerHTML += Object.keys(EQP).map(n => `<option>${n}</option>`).join('');
function drawEq() {
  $('eqOn').classList.toggle('on', eq.on);
  document.querySelectorAll('[data-eq]').forEach(r => {
    const i = +r.dataset.eq; r.value = i < 0 ? eq.preamp : eq.bands[i];
    r.style.setProperty('--p', (+r.value + 12) / 24 * 100 + '%');
    r.title = (r.value > 0 ? '+' : '') + r.value + ' dB';
  });
}
const saveEq = () => { clearTimeout(eqTimer); eqTimer = setTimeout(() => settingsPost({ eq_on: eq.on, eq_preamp: eq.preamp, eq_bands: eq.bands }), 120); };
$('eqGrid').oninput = e => { const i = +e.target.dataset.eq; if (i < 0) eq.preamp = +e.target.value; else eq.bands[i] = +e.target.value; drawEq(); saveEq(); };
$('eqOn').onclick = () => { eq.on = !eq.on; drawEq(); saveEq(); };
$('eqFlat').onclick = () => { eq.preamp = 0; eq.bands = Array(10).fill(0); drawEq(); saveEq(); };
$('eqPreset').onchange = e => {
  const p = EQP[e.target.value]; e.target.value = ''; if (!p) return;
  eq = { on: true, preamp: p[0], bands: [...p[1]] }; drawEq(); saveEq();
};
async function loadEq() { const s = await api('/api/settings'); eq = { on: !!s.eq_on, preamp: s.eq_preamp || 0, bands: s.eq_bands || Array(10).fill(0) }; drawEq(); }

async function poll() {
  try { dev = await api('/api/status'); } catch { $('state').textContent = 'OFFLINE'; return; }
  const a = dev.audio, n = dev.now, w = dev.wifi, s = dev.system;
  const active = !['stopped', 'paused', 'error'].includes(a.state);
  $('glyph').innerHTML = a.state === 'paused' ? '&#10074;&#10074;' : active ? '&#9654;' : '&#9632;';
  $('time').textContent = clock(a.position_ms);
  $('state').textContent = a.state.toUpperCase();
  $('state').className = a.state === 'playing' ? 'green' : a.state === 'error' ? 'red' : active ? 'amber' : 'label';
  const radio = n.mode === 'radio';
  let text = radio ? `${n.station + 1}. ${n.title}` : n.title;
  if (a.state === 'error') text += ' - ERROR: ' + a.error;
  else if (radio && a.title) text += ' - ' + a.title;
  if ($('marquee').textContent !== text) $('marquee').textContent = text;
  $('sub').textContent = radio ? `${n.subtitle} ${a.station ? '- ' + a.station : ''}` : n.subtitle;
  $('dur').textContent = a.duration_ms ? `${clock(a.position_ms)} / ${clock(a.duration_ms)}` : '';
  $('kbps').textContent = a.bitrate_kbps ? a.bitrate_kbps + ' kbps' : '--- kbps';
  $('khz').textContent = a.sample_rate ? Math.round(a.sample_rate / 1000) + ' kHz' : '-- kHz';
  $('chan').textContent = !a.channels ? '-----' : a.channels === 1 ? 'MONO' : 'STEREO';
  $('codec').textContent = a.codec || '---';
  $('buf').style.width = a.buffer_percent + '%';
  $('mode').textContent = radio ? 'RADIO' : 'PODCAST';
  $('fav').classList.toggle('on', radio && n.favorite);
  $('fav').classList.toggle('dis', !radio);
  document.querySelectorAll('.seek').forEach(b => b.classList.toggle('dis', !a.seekable));
  if (document.activeElement !== $('vol')) {
    $('vol').value = a.volume; $('vol').style.setProperty('--p', a.volume + '%'); $('volv').textContent = a.volume;
  }
  $('wifiMini').textContent = w.state === 'connected' ? `WIFI ${w.rssi}dBm` : w.state.toUpperCase();
  $('verMini').textContent = s.version;
  $('wSsid').textContent = w.ssid || '-'; $('wIp').textContent = w.ip || '-'; $('wRssi').textContent = w.state === 'connected' ? w.rssi + ' dBm' : w.state;
  $('sVer').textContent = s.version; $('sSlot').textContent = s.slot;
  $('sHeap').textContent = `${Math.round(s.heap / 1024)} KB (min ${Math.round(s.heap_min / 1024)})`;
  $('sPsram').textContent = (s.psram / 1048576).toFixed(1) + ' MB';
  $('sUp').textContent = clock(s.uptime_s * 1000); $('sSd').textContent = s.sd ? 'YES' : 'NO';
  $('sPwr').textContent = s.power === 'battery' ? s.battery_percent + '%' : '5V';
  if (n.revision !== shownRev) { shownRev = n.revision; loadQuick(); }
}

let quickEpisodes = [], quickPodcast = null;
async function loadQuick() {
  const n = dev.now;
  if (n.mode === 'radio') {
    const list = (await api('/api/stations')).stations || [];
    $('quick').innerHTML = list.map((s, i) => row(i + 1, s.name, (s.favorite ? '&#9733; ' : '') + esc(s.genre), '', i === n.station ? 'sel' : '')).join('');
    $('quick').onclick = e => { const r = e.target.closest('.row'); r && player({ cmd: 'station', value: [...r.parentNode.children].indexOf(r) }); };
  } else {
    const p = await api('/api/podcasts');
    quickEpisodes = p.playing_episodes || []; quickPodcast = p.playing_podcast;
    $('quick').innerHTML = quickEpisodes.map((e, i) => row(i + 1, e.title, e.resume_ms ? '&#9654; ' + clock(e.resume_ms) : esc(e.date), '', i === n.episode_index ? 'sel' : '')).join('');
    $('quick').onclick = e => {
      const r = e.target.closest('.row');
      r && api('/api/podcasts', { cmd: 'play', podcast: quickPodcast, episodes: quickEpisodes, index: [...r.parentNode.children].indexOf(r) }).then(poll);
    };
  }
}

// --------------------------------------------------------------------------------------------- stations
let stations = [];
function drawStations() {
  $('stTable').innerHTML = stations.map((s, i) => `<tr data-i="${i}">
    <td style="width:24px" class="green">${i + 1}.</td>
    <td><input type="text" data-k="name" value="${esc(s.name)}"></td>
    <td><input type="text" data-k="url" value="${esc(s.url)}"></td>
    <td style="width:90px"><input type="text" data-k="genre" value="${esc(s.genre)}"></td>
    <td style="width:20px"><button class="check ${s.favorite ? 'on' : ''}" data-act="fav" title="Favorite"></button></td>
    <td style="width:120px;white-space:nowrap"><button class="btn" data-act="play">&#9654;</button><button class="btn" data-act="up">&uarr;</button><button class="btn" data-act="down">&darr;</button><button class="btn" data-act="del">X</button></td></tr>`).join('');
}
async function loadStations() { stations = (await api('/api/stations')).stations || []; drawStations(); loadCountries(); }
$('stTable').oninput = e => { const tr = e.target.closest('tr'); stations[+tr.dataset.i][e.target.dataset.k] = e.target.value; $('stMsg').textContent = 'unsaved changes'; };
$('stTable').onclick = e => {
  const act = e.target.dataset.act; if (!act) return;
  const i = +e.target.closest('tr').dataset.i;
  if (act === 'play') return player({ cmd: 'station', value: i });
  if (act === 'fav') stations[i].favorite = !stations[i].favorite;
  if (act === 'del') stations.splice(i, 1);
  if (act === 'up' && i > 0) [stations[i - 1], stations[i]] = [stations[i], stations[i - 1]];
  if (act === 'down' && i < stations.length - 1) [stations[i + 1], stations[i]] = [stations[i], stations[i + 1]];
  drawStations(); $('stMsg').textContent = 'unsaved changes';
};
$('stAdd').onclick = () => { stations.push({ name: 'New station', url: 'http://', genre: '', country: '', favorite: false }); drawStations(); };
$('stSave').onclick = async () => {
  const r = await api('/api/stations', { stations: stations.filter(s => s.url.includes('://')) }, 'PUT');
  $('stMsg').textContent = r.error || 'saved'; loadStations();
};
// Same curated genres as app::RADIO_GENRES; any mix of name, genre, country and order (nothing = most played anywhere).
const GENRES = { Pop: 'pop', Rock: 'rock', Jazz: 'jazz', Classical: 'classical', Electronic: 'electronic', Chillout: 'chillout', Ambient: 'ambient',
  'Hip-hop': 'hip hop', Latin: 'latin', Oldies: 'oldies', '80s': '80s', Metal: 'metal', Country: 'country', Blues: 'blues', Reggae: 'reggae', News: 'news' };
$('rbTag').innerHTML += Object.entries(GENRES).map(([l, t]) => `<option value="${t}">${l}</option>`).join('');
let found = [], rbOrder = 'popular', rbCountries = false;
$('rbOrder').onclick = e => { const b = e.target.closest('[data-o]'); if (!b) return; rbOrder = b.dataset.o;
  document.querySelectorAll('#rbOrder .btn').forEach(x => x.classList.toggle('on', x === b)); $('rbSearch').onclick(); };
$('rbTag').onchange = $('rbCountry').onchange = () => $('rbSearch').onclick();
async function loadCountries() {
  if (rbCountries) return; rbCountries = true;
  const r = await api('/api/stations/countries');
  $('rbCountry').innerHTML += (r.countries || []).map(c => `<option value="${esc(c.code)}">${esc(c.name)} (${c.stations})</option>`).join('');
}
$('rbSearch').onclick = async () => {
  const p = new URLSearchParams({ q: $('rbQ').value.trim(), tag: $('rbTag').value, country: $('rbCountry').value, order: rbOrder });
  $('rbMsg').textContent = 'Searching...'; $('rbList').innerHTML = '';
  const r = await api('/api/stations/search?' + p);
  found = r.results || [];
  $('rbMsg').textContent = r.error || `${found.length} stations: play adds it to the list, + only adds it.`;
  $('rbList').innerHTML = found.map((s, i) => row(i + 1, s.name, esc([s.genre, s.country].filter(Boolean).join(' - ')),
    `<button class="btn" data-rb="1" data-i="${i}">&#9654;</button><button class="btn" data-rb="0" data-i="${i}">+</button>`)).join('');
};
$('rbQ').onkeydown = e => e.key === 'Enter' && $('rbSearch').onclick();
$('rbList').onclick = async e => {
  const b = e.target.closest('[data-rb]'); if (!b) return;
  const r = await api('/api/player', { cmd: 'add_station', station: found[+b.dataset.i], value: +b.dataset.rb });
  $('rbMsg').textContent = r.error || (b.dataset.rb === '1' ? 'Playing; added to the list.' : 'Added to the list.');
  loadStations(); poll();
};
$('stImport').onchange = async e => {
  const f = e.target.files[0]; if (!f) return;
  const r = await api('/api/stations/import', await f.text());
  $('stMsg').textContent = r.error || `${r.added} stations added`; e.target.value = ''; loadStations();
};

// --------------------------------------------------------------------------------------------- podcasts
let podList = [], podShow = null, podEpisodes = [], podSubscribed = false;
async function loadPodcasts() {
  const p = await api('/api/podcasts');
  if (!podList.searched) { podList = p.subscriptions || []; drawPodList('SUBSCRIPTIONS'); }
  $('histList').innerHTML = (p.history || []).map(h => row(0, h.title, esc(h.podcast || 'radio') + (h.resume_ms ? ' &#9654;' + clock(h.resume_ms) : ''))).join('');
}
function drawPodList(title) {
  $('podListTitle').textContent = title;
  $('podList').innerHTML = podList.map((p, i) => row(i + 1, p.title, esc(p.author) + (p.subscribed ? ' &#10003;' : ''))).join('') || '<div class="row muted">Nothing here yet: search above.</div>';
}
$('podList').onclick = e => { const r = e.target.closest('.row'); const p = r && podList[[...r.parentNode.children].indexOf(r)]; p && openFeed(p); };
$('podSearch').onclick = async () => {
  const q = $('podQ').value.trim(); if (!q) return;
  $('podMsg').textContent = 'Searching...';
  const r = await api(`/api/podcasts/search?dir=${$('podDir').value}&q=${encodeURIComponent(q)}`);
  podList = r.results || []; podList.searched = true;
  $('podMsg').textContent = r.error || ''; drawPodList(`RESULTS FOR "${q.toUpperCase()}"`);
};
$('podQ').onkeydown = e => e.key === 'Enter' && $('podSearch').onclick();
$('podOpen').onclick = () => $('podFeed').value && openFeed({ feed_url: $('podFeed').value.trim(), title: '', author: '', image: '' });
async function openFeed(p) {
  $('podMsg').textContent = 'Loading feed...';
  const r = await api('/api/podcasts/feed?url=' + encodeURIComponent(p.feed_url));
  if (r.error) { $('podMsg').textContent = r.error; return; }
  $('podMsg').textContent = '';
  podShow = { ...r.podcast, title: p.title || r.podcast.title, author: p.author || r.podcast.author, image: p.image || '' };
  podEpisodes = r.episodes; podSubscribed = r.subscribed;
  $('epBox').style.display = '';
  $('epTitle').textContent = `${podShow.title} - ${podEpisodes.length} episodes`;
  $('epSub').textContent = podSubscribed ? 'Unsubscribe' : 'Subscribe';
  $('epList').innerHTML = podEpisodes.map((e, i) => row(i + 1, e.title,
    (e.resume_ms ? `<span class="res"><i style="width:${e.duration_s ? Math.min(100, e.resume_ms / 10 / e.duration_s) : 50}%"></i></span> ` : '') +
    esc(e.date) + (e.duration_s ? ' ' + Math.round(e.duration_s / 60) + 'm' : ''))).join('');
  $('epBox').scrollIntoView({ behavior: 'smooth' });
}
$('epList').onclick = e => {
  const r = e.target.closest('.row'); if (!r) return;
  api('/api/podcasts', { cmd: 'play', podcast: podShow, episodes: podEpisodes, index: [...r.parentNode.children].indexOf(r) }).then(poll);
};
$('epSub').onclick = async () => {
  await api('/api/podcasts', { cmd: podSubscribed ? 'unsubscribe' : 'subscribe', podcast: podShow });
  podSubscribed = !podSubscribed; $('epSub').textContent = podSubscribed ? 'Unsubscribe' : 'Subscribe';
  if (!podList.searched) loadPodcasts();
};

// ---------------------------------------------------------------------------------------------- weather
const WMO = { 0: 'CLEAR', 1: 'MAINLY CLEAR', 2: 'PARTLY CLOUDY', 3: 'OVERCAST', 45: 'FOG', 48: 'RIME FOG', 51: 'DRIZZLE', 53: 'DRIZZLE',
  55: 'DRIZZLE', 56: 'FREEZING DRIZZLE', 57: 'FREEZING DRIZZLE', 61: 'RAIN', 63: 'RAIN', 65: 'HEAVY RAIN', 66: 'FREEZING RAIN',
  67: 'FREEZING RAIN', 71: 'SNOW', 73: 'SNOW', 75: 'HEAVY SNOW', 77: 'SNOW GRAINS', 80: 'SHOWERS', 81: 'SHOWERS', 82: 'HEAVY SHOWERS',
  85: 'SNOW SHOWERS', 86: 'SNOW SHOWERS', 95: 'THUNDERSTORM', 96: 'STORM + HAIL', 99: 'STORM + HAIL' };
let wx = {}, places = [];
const deg = (c, f) => f ? (c * 9 / 5 + 32).toFixed(1) + '°F' : c.toFixed(1) + '°C';
async function loadWeather() {
  wx = await api('/api/weather');
  document.querySelectorAll('[data-f]').forEach(b => b.classList.toggle('on', (+b.dataset.f === 1) === wx.fahrenheit));
  document.querySelectorAll('[data-auto]').forEach(b => b.classList.toggle('on', (+b.dataset.auto === 1) === wx.home_auto_ip));
  $('wxRefresh').value = wx.refresh_min >= 60 ? '60' : '30';
  $('wxLocate').classList.toggle('dis', !wx.home_auto_ip);
  $('wxCities').innerHTML = (wx.cities || []).map((c, i) => `<div class="sunken bev2 city">
    <div class="rowf"><span class="amber grow">${esc(c.name)}${c.country ? ', ' + esc(c.country) : ''}${c.home ? ' - HOME' : ''}</span>
    ${c.home && wx.home_auto_ip ? '' : `<button class="btn" data-rm="${i}">X</button>`}</div>
    ${c.valid ? `<div class="t">${deg(c.temp_c, wx.fahrenheit)}</div><div class="green">${WMO[c.code] || 'CODE ' + c.code}</div>
    <div class="muted">feels ${deg(c.feels_c, wx.fahrenheit)} · ${c.humidity}% · ${Math.round(wx.fahrenheit ? c.wind_kmh * 0.621 : c.wind_kmh)} ${wx.fahrenheit ? 'mph' : 'km/h'} · ${esc(c.updated)}</div>
    <div class="muted">${c.days.map(d => `${d.dow} <span class="amber">${Math.round(wx.fahrenheit ? d.hi_c * 9 / 5 + 32 : d.hi_c)}°</span>/${Math.round(wx.fahrenheit ? d.lo_c * 9 / 5 + 32 : d.lo_c)}°`).join(' · ')}</div>`
    : '<div class="muted">no data yet</div>'}</div>`).join('') || '<div class="muted">No cities yet.</div>';
}
const settingsPost = body => api('/api/settings', body);
document.querySelectorAll('[data-f]').forEach(b => b.onclick = () => settingsPost({ fahrenheit: b.dataset.f === '1' }).then(loadWeather));
document.querySelectorAll('[data-auto]').forEach(b => b.onclick = () => settingsPost({ home_auto_ip: b.dataset.auto === '1' }).then(loadWeather));
$('wxRefresh').onchange = e => settingsPost({ weather_refresh_min: +e.target.value });
$('wxRefreshNow').onclick = () => api('/api/weather', { cmd: 'refresh' }).then(() => setTimeout(loadWeather, 3000));
$('wxLocate').onclick = () => api('/api/weather', { cmd: 'locate' }).then(() => setTimeout(loadWeather, 4000));
$('wxCities').onclick = e => e.target.dataset.rm && api('/api/weather', { cmd: 'remove', index: +e.target.dataset.rm }).then(loadWeather);
$('wxSearch').onclick = async () => {
  const q = $('wxQ').value.trim(); if (!q) return;
  $('wxMsg').textContent = 'Searching...';
  const r = await api('/api/weather/search?q=' + encodeURIComponent(q));
  places = r.results || []; $('wxMsg').textContent = r.error || 'Click a place to add it.';
  $('wxResults').innerHTML = places.map((p, i) => row(i + 1, `${p.name}${p.region ? ', ' + p.region : ''}`, esc(p.country))).join('');
};
$('wxQ').onkeydown = e => e.key === 'Enter' && $('wxSearch').onclick();
$('wxResults').onclick = async e => {
  const r = e.target.closest('.row'); if (!r) return;
  const res = await api('/api/weather', { cmd: 'add', place: places[[...r.parentNode.children].indexOf(r)] });
  $('wxMsg').textContent = res.error || 'Added; fetching...'; $('wxResults').innerHTML = '';
  loadWeather(); setTimeout(loadWeather, 4000);
};

// ------------------------------------------------------------------------------------------------- news
let news = {};
const safeLink = u => /^https?:\/\//i.test(u || '') ? u : '#';  // feed text is untrusted: no javascript: links
async function loadNews() {
  news = await api('/api/news');
  const feeds = news.feeds || [], items = news.items || [];
  $('nwRefresh').value = String(news.refresh_min); $('nwMax').value = String(news.max_items); $('nwMarks').checked = news.mark_new;
  $('nwAdd').classList.toggle('dis', feeds.length >= news.max_feeds);
  $('nwFeeds').innerHTML = feeds.map((f, i) => row(i + 1, f.name,
    (f.ok ? `&#10003; ${f.items}` : f.fetched ? `<span class="amber">${esc(f.error)}</span>` : '--') + ` <span class="muted">${esc(f.url)}</span>`,
    `<button class="btn" data-rm="${i}">X</button>`)).join('') || '<div class="row muted">No feeds yet: add an RSS or Atom URL above.</div>';
  $('nwTitle').textContent = `HEADLINES (${items.length})`;
  $('nwItems').innerHTML = items.map(it => `<div class="row"><span class="meta"><span class="amber">${esc(it.source.toUpperCase())}</span> ${esc(it.age)}${news.mark_new && it.fresh ? ' <b class="new">NEW</b>' : ''}</span>
    <a href="${esc(safeLink(it.link))}" target="_blank" rel="noopener noreferrer">${esc(it.title)}</a>${it.summary ? `<div class="sum">${esc(it.summary)}</div>` : ''}</div>`).join('')
    || '<div class="row muted">No headlines yet.</div>';
}
$('nwAdd').onclick = async () => {
  const url = $('nwUrl').value.trim(); if (!url) return;
  $('nwMsg').textContent = 'Checking the feed...';
  const r = await api('/api/news', { cmd: 'add', url });
  $('nwMsg').textContent = r.error ? 'Not added: ' + r.error : 'Added; fetching headlines...';
  if (!r.error) { $('nwUrl').value = ''; setTimeout(loadNews, 5000); }
  loadNews();
};
$('nwUrl').onkeydown = e => e.key === 'Enter' && $('nwAdd').onclick();
$('nwFeeds').onclick = e => e.target.dataset.rm && confirm('Remove this feed?') && api('/api/news', { cmd: 'remove', index: +e.target.dataset.rm }).then(loadNews);
$('nwRefresh').onchange = e => settingsPost({ news_refresh_min: +e.target.value });
$('nwMax').onchange = e => settingsPost({ news_max_items: +e.target.value }).then(() => setTimeout(loadNews, 4000));
$('nwMarks').onchange = e => settingsPost({ news_mark_new: e.target.checked }).then(loadNews);
$('nwRefreshNow').onclick = () => {
  $('nwMsg').textContent = 'Refreshing...';
  api('/api/news', { cmd: 'refresh' }).then(() => setTimeout(() => { $('nwMsg').textContent = ''; loadNews(); }, 5000));
};
$('nwRead').onclick = () => api('/api/news', { cmd: 'viewed' }).then(loadNews);

// ----------------------------------------------------------------------------------------------- system
async function loadSettings() {
  const s = await api('/api/settings');
  document.querySelectorAll('[data-set]').forEach(el => {
    const v = s[el.dataset.set];
    if (el.type === 'checkbox') el.checked = !!v; else el.value = v ?? '';
    if (el.type === 'range') el.style.setProperty('--p', el.value + '%');
  });
}
document.querySelectorAll('[data-set]').forEach(el => el.onchange = () => {
  const v = el.type === 'checkbox' ? el.checked : el.type === 'range' || 'num' in el.dataset ? +el.value : el.value;
  settingsPost({ [el.dataset.set]: v });
});
document.querySelector('[data-set=brightness]').oninput = e => e.target.style.setProperty('--p', e.target.value + '%');
$('wScan').onclick = async () => {
  $('wList').innerHTML = '<div class="row">Scanning...</div>';
  const r = await api('/api/wifi/scan');
  $('wList').innerHTML = (r.networks || []).map(n => row(0, n.ssid, `${n.rssi} dBm ${n.secure ? '&#128274;' : 'open'}`)).join('') || '<div class="row">No networks found.</div>';
};
$('wList').onclick = e => { const r = e.target.closest('.row'); if (r?.querySelector('.name')) { $('wName').value = r.querySelector('.name').textContent; $('wPass').focus(); } };
$('wJoin').onclick = async () => {
  const r = await api('/api/wifi', { ssid: $('wName').value, password: $('wPass').value });
  $('wMsg').textContent = r.error || 'Connecting... the device may get a new IP address.';
};
$('reboot').onclick = () => confirm('Reboot the device?') && api('/api/reboot', {}).then(() => $('otaMsg').textContent = 'Rebooting...');
$('otaGo').onclick = () => {
  const f = $('otaFile').files[0]; if (!f) return;
  if (!confirm(`Flash ${f.name} (${Math.round(f.size / 1024)} KB) and reboot?`)) return;
  const x = new XMLHttpRequest();
  x.open('POST', '/api/ota');
  x.upload.onprogress = e => { $('otaProg').value = e.loaded * 100 / e.total; };
  x.onload = () => { let j = {}; try { j = JSON.parse(x.responseText); } catch {} $('otaMsg').textContent = j.error || 'Done, rebooting. Reload in ~20 s.'; };
  x.onerror = () => { $('otaMsg').textContent = 'Upload failed'; };
  $('otaMsg').textContent = 'Uploading (playback stopped)...';
  x.send(f);
};

poll();
loadEq();
setInterval(poll, 1000);
