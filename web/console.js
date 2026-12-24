// WinESP32 Web Console. Talks to the REST API in components/web_server/web.cpp; dev is polled every second.
'use strict';
const $ = id => document.getElementById(id);
const esc = s => String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);

// Where the fixed-size scrollbar slider sits in its groove (retro.css). Once a second too: a list can grow without a scroll.
function slide(el) {
  const part = (pos, room) => room > 0 ? Math.min(1, Math.max(0, pos / room)) : 0;
  el.style.setProperty('--sbx', part(el.scrollLeft, el.scrollWidth - el.clientWidth));
  el.style.setProperty('--sby', part(el.scrollTop, el.scrollHeight - el.clientHeight));
}
document.addEventListener('scroll', e => slide(e.target === document ? document.documentElement : e.target), true);
setInterval(() => document.querySelectorAll('[style*="--sby"]').forEach(slide), 1000);

async function api(path, body, method) {
  const opts = body === undefined ? { method: method || 'GET' } : {
    method: method || 'POST', body: typeof body === 'string' ? body : JSON.stringify(body),
    headers: { 'Content-Type': typeof body === 'string' ? 'text/plain' : 'application/json' },
  };
  const r = await fetch(path, opts);
  if (r.status === 401 && path !== '/api/login' && $('login').hidden) { $('login').hidden = false; $('loginPw').focus(); }
  const j = await r.json().catch(() => ({}));
  if (!r.ok && !j.error) j.error = 'HTTP ' + r.status;
  return j;
}
let showLeft = localStorage.getItem('timeLeft') === '1';
const clock = ms => {
  const s = Math.floor(ms / 1000), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, ss = String(s % 60).padStart(2, '0');
  return h ? `${h}:${String(m).padStart(2, '0')}:${ss}` : `${String(m).padStart(2, '0')}:${ss}`;
};
// ------------------------------------------------------------------------------------------------- i18n
// English text is the key (same rule as ui_retro/i18n.cpp). The static page is translated once at load, before any
// device data is shown, so station names and headlines are never touched; script text goes through t() / tf().
// Changing the language saves it on the device (settings.language, shared with the screen) and reloads the page.
const LANG = {
  es: {
    'Player': 'Reproductor', 'Stations': 'Emisoras', 'Weather': 'Clima', 'News': 'Noticias', 'System': 'Sistema',
    'STOPPED': 'PARADO', 'CONNECTING': 'CONECTANDO', 'BUFFERING': 'CARGANDO', 'PLAYING': 'SONANDO', 'PAUSED': 'PAUSA',
    'RECONNECTING': 'RECONEXIÓN', 'OFFLINE': 'SIN RED', 'STEREO': 'ESTÉREO', 'BUFFER': 'BÚFER', 'VOLUME': 'VOLUMEN', 'needs the external stereo output': 'requiere la salida estéreo externa', 'Double click: center': 'Doble clic: centro',
    'LYRICS': 'LETRA', 'Amber': 'Ámbar', 'Cover colors': 'Colores de la tapa', 'Neon': 'Neón', 'Blue': 'Azul', 'Paper': 'Papel', 'Random (each song)': 'Al azar (cada canción)', 'fill word by word (estimated; off: the whole line lights up)': 'por palabra (estimado; si no, se ilumina la línea entera)',
    'Full screen, for a TV or a monitor': 'Pantalla completa, para una TV o un monitor',
    'SONGS HEARD': 'CANCIONES OÍDAS', 'Kept': 'Guardadas', 'Clear': 'Vaciar', 'Keep this song': 'Guardar esta canción', 'Podcast speed': 'Velocidad del podcast', 'Lyrics': 'Letra',
    'Clear the list? Kept songs stay.': '¿Vaciar la lista? Las guardadas se quedan.', 'Nothing here yet: songs show up as the radio plays them.': 'Nada aún: las canciones aparecen cuando suenan en la radio.',
    'PLAY URL': 'URL', 'Play': 'Reproducir', 'EQUALIZER': 'ECUALIZADOR', 'Presets...': 'Presets...', 'Flat': 'Plano', 'Save...': 'Guardar...', 'Preset name': 'Nombre del preset',
    'Only 8 custom presets: delete one first.': 'Solo 8 presets propios: borra uno primero.',
    'Bass': 'Graves', 'Treble': 'Agudos', 'Speech': 'Voz', 'Classical': 'Clásica', 'QUICK PLAYLIST': 'LISTA RÁPIDA',
    'Save list': 'Guardar lista', '+ Add': '+ Agregar', 'Export M3U': 'Exportar M3U', 'Export JSON': 'Exportar JSON',
    'Import': 'Importar', 'Favorite': 'Favorita', 'Favorites': 'Favoritas', 'Logo URL (PNG/JPEG)': 'URL del logo (PNG/JPEG)', 'No favorites: press FAV while a station plays.': 'Sin favoritas: pulsa FAV mientras suena una emisora.', 'unsaved changes': 'cambios sin guardar', 'saved': 'guardado',
    'New station': 'Nueva emisora', 'Playlists': 'Listas', 'Playlist name': 'Nombre de la lista', 'Delete': 'Borrar',
    'No playlists yet': 'Sin listas', 'FILE': 'ARCHIVO', 'New playlist': 'Nueva lista', 'Delete this playlist?': '¿Borrar esta lista?',
    'ADD TO THE PLAYLIST': 'AÑADIR A LA LISTA', '+ Station': '+ Emisora', '+ Stream': '+ Emisión', '+ File': '+ Archivo', '+ New': '+ Nueva',
    'Format...': 'Formatear...', 'ERASE THE SD CARD': 'BORRAR LA TARJETA SD', 'Type FORMAT to confirm': 'Escribe FORMAT para confirmar',
    'Admin password': 'Clave de administrador', 'Erase and format': 'Borrar y formatear', 'Reading the card...': 'Leyendo la tarjeta...',
    'This %s card holds %s. Everything on it is erased for good: music, playlists, all folders. The device first keeps its own data in its internal flash.': 'Esta tarjeta de %s tiene %s. Se borra todo para siempre: música, listas, todas las carpetas. Antes, el equipo guarda sus propios datos en su memoria interna.',
    'Formatting the card: do not remove it...': 'Formateando la tarjeta: no la saques...',
    'Formatted. Move the data onto it with Use SD card (or answer on the device).': 'Formateada. Pasa los datos con Usar la SD (o responde en el equipo).',
    'Format failed. Try again, or format the card on a computer.': 'Falló el formateo. Reintenta o formatea la tarjeta en una computadora.',
    'Stream address (http://...)': 'Dirección de la emisión (http://...)', 'Name': 'Nombre', 'imported': 'importada',
    'File on the SD card, e.g. Pop/Song.mp3': 'Archivo en la tarjeta SD, ej. Pop/Cancion.mp3',
    'A stream address starts with http:// or https://': 'La dirección de una emisión empieza con http:// o https://',
    'saved; %d items dropped: they need an http(s) address, or an SD path like Pop/Song.mp3': 'guardada; %d elementos descartados: necesitan una dirección http(s) o una ruta de la SD como Pop/Cancion.mp3',
    'A playlist mixes radio streams and SD files. Streams work without a card; the Player\'s loop and shuffle buttons apply to the playlist.': 'Una lista mezcla emisoras y archivos de la SD. Las emisoras funcionan sin tarjeta; los botones de repetir y aleatorio del reproductor se aplican a la lista.', '%d stations added': '%d emisoras agregadas',
    'Default order': 'Orden normal', 'By bitrate': 'Por bitrate', 'By name': 'Por nombre',
    'DISCOVER STATIONS': 'DESCUBRIR EMISORAS', 'Trending': 'Tendencia',
    'Top voted': 'Más votadas', 'Any genre': 'Cualquier género', 'Anywhere': 'Todo el mundo',
    'Station name (optional)': 'Nombre de la emisora (opcional)', 'Find': 'Buscar', 'Searching...': 'Buscando...',
    '%d stations: click one to try it (FAV keeps it), + adds it to the list.': '%d emisoras: clic para probarla (FAV la guarda), + la agrega a la lista.',
    'Playing on trial: FAV keeps it.': 'Sonando a prueba: FAV la guarda.',
    'INTERNET UPDATE': 'ACTUALIZAR POR INTERNET', 'SD CARD': 'TARJETA SD', 'FLASH': 'FLASH', 'DATA': 'DATOS', 'no card': 'sin tarjeta',
    'SD MUSIC': 'MÚSICA SD', 'Upload': 'Subir', 'Uploading %d of %d: %s': 'Subiendo %d de %d: %s', '%d files on the card.': '%d archivos en la tarjeta.',
    'Eject SD card': 'Expulsar la SD', 'Use SD card': 'Usar la SD', 'Ejected: you can remove the card.': 'Expulsada: ya puedes quitar la tarjeta.',
    'Moving the data to the card...': 'Pasando los datos a la tarjeta...', 'Check for updates': 'Buscar actualización', 'Install': 'Instalar',
    'Checking...': 'Buscando...', '%s available (this is %s).': '%s disponible (esta es %s).', 'Up to date (%s).': 'Al día (%s).',
    'Install the update? Playback stops and the device reboots.': '¿Instalar la actualización? Se detiene la música y el equipo se reinicia.',
    'Downloading...': 'Descargando...', 'Downloading... %d%': 'Descargando... %d%', 'Added to the list.': 'Agregada a la lista.',
    'Electronic': 'Electrónica', 'Latin': 'Latina', 'Oldies': 'Del recuerdo', '80s': 'Los 80',
    'Search podcasts': 'Buscar podcasts', 'Search': 'Buscar', 'Or a feed URL: https://.../rss': 'O la URL de un feed: https://.../rss',
    'Open feed': 'Abrir feed', 'SUBSCRIPTIONS': 'SUSCRIPCIONES', 'Subscribe': 'Suscribir', 'Unsubscribe': 'Desuscribir',
    'HISTORY': 'HISTORIAL', 'radio': 'radio', 'Nothing here yet: search above.': 'Nada por aquí: busca arriba.',
    'RESULTS FOR "%s"': 'RESULTADOS DE "%s"', 'Loading feed...': 'Cargando feed...', '%d episodes': '%d episodios',
    'UNITS': 'UNIDADES', 'REFRESH': 'ACTUALIZAR', 'Refresh now': 'Actualizar ya', 'HOME': 'UBICACIÓN', 'Auto-IP': 'IP auto',
    'Locate now': 'Ubicar', 'ADD CITY': 'AGREGAR CIUDAD', 'City name': 'Nombre de la ciudad', 'feels': 'sensación',
    'no data yet': 'sin datos', 'No cities yet.': 'Sin ciudades.', 'Click a place to add it.': 'Toca un lugar para agregarlo.',
    'Added; fetching...': 'Agregada; descargando...', 'CODE %s': 'CÓDIGO %s',
    'CLEAR': 'DESPEJADO', 'MAINLY CLEAR': 'CASI DESPEJADO', 'PARTLY CLOUDY': 'ALGO NUBLADO', 'OVERCAST': 'NUBLADO', 'FOG': 'NIEBLA',
    'RIME FOG': 'NIEBLA HELADA', 'DRIZZLE': 'LLOVIZNA', 'FREEZING DRIZZLE': 'LLOVIZNA HELADA', 'RAIN': 'LLUVIA',
    'HEAVY RAIN': 'LLUVIA FUERTE', 'FREEZING RAIN': 'LLUVIA HELADA', 'SNOW': 'NIEVE', 'HEAVY SNOW': 'NEVADA FUERTE',
    'SNOW GRAINS': 'GRANOS DE NIEVE', 'SHOWERS': 'CHUBASCOS', 'HEAVY SHOWERS': 'CHUBASCOS FUERTES', 'SNOW SHOWERS': 'NEVADAS',
    'THUNDERSTORM': 'TORMENTA', 'STORM + HAIL': 'TORMENTA + GRANIZO',
    'MON': 'LUN', 'TUE': 'MAR', 'WED': 'MIÉ', 'THU': 'JUE', 'FRI': 'VIE', 'SAT': 'SÁB', 'SUN': 'DOM',
    'ADD FEED': 'AGREGAR FUENTE', 'https://example.com/rss.xml (RSS or Atom)': 'https://ejemplo.com/rss.xml (RSS o Atom)',
    'Add': 'Agregar', 'FETCH NEWS': 'DESCARGAR NOTICIAS', 'Fetch this feed': 'Descargar este feed', 'off': 'apagado', 'HEADLINES': 'TITULARES', 'NEW marks': 'marcar NUEVAS', 'Mark all read': 'Marcar todo leído', 'Clear headlines': 'Borrar titulares',
    'No feeds yet: add an RSS or Atom URL above.': 'Sin fuentes: agrega una URL RSS o Atom arriba.',
    'HEADLINES (%d)': 'TITULARES (%d)', 'NEW': 'NUEVO', 'No headlines yet.': 'Sin titulares todavía.',
    'Checking the feed...': 'Revisando la fuente...', 'Not added: %s': 'No se agregó: %s',
    'Added; fetching headlines...': 'Agregada; descargando titulares...', 'Remove this feed?': '¿Quitar esta fuente?',
    'Refreshing...': 'Actualizando...', 'now': 'ahora', 'Jan': 'Ene', 'Apr': 'Abr', 'Aug': 'Ago', 'Dec': 'Dic',
    'Scan': 'Buscar', 'SSID (hidden networks too)': 'SSID (también redes ocultas)', 'Password': 'Clave', 'Connect': 'Conectar',
    'Scanning...': 'Buscando...', 'open': 'abierta', 'No networks found.': 'No hay redes.',
    'Connecting... the device may get a new IP address.': 'Conectando... el equipo puede cambiar de dirección IP.',
    'SETTINGS (saved on change)': 'AJUSTES (se guardan al cambiar)', 'LANGUAGE': 'IDIOMA', 'BRIGHTNESS': 'BRILLO', 'SCROLL SPEED': 'VELOCIDAD TEXTO', 'Slow': 'Lenta', 'Medium': 'Media', 'Fast': 'Rápida',
    'AUDIO OUTPUT': 'SALIDA DE AUDIO', 'Onboard speaker': 'Parlante interno', 'External I2S': 'I2S externo',
    'POWER SOUND': 'SONIDO DE ENCENDIDO', 'chime when starting and powering off': 'melodía al encender y apagar', 'CHANNELS': 'CANALES', 'REPEAT': 'REPETIR', 'Off (stop after the last)': 'No (parar tras la última)', 'SHUFFLE': 'ALEATORIO', 'random order (SD music)': 'orden aleatorio (música SD)', 'Repeat folder': 'Repetir carpeta', 'Repeat track': 'Repetir pista', '(SD music)': '(música SD)', 'Stereo': 'Estéreo', 'Mono downmix': 'Mono', 'RING BUFFER': 'BÚFER', 'KB (after reboot)': 'KB (al reiniciar)',
    'ENCODER DIAL': 'PERILLA', 'Volume': 'Volumen', 'Station': 'Emisora', 'SCREENSAVER': 'SALVAPANTALLA', 'SCREEN OFF': 'APAGAR LCD', 'PIN LOCK': 'BLOQUEO PIN', '4 digits asked before a tap or the knob leaves the screensaver': '4 dígitos pedidos al tocar o girar la perilla para salir del salvapantalla', 'DIM': 'ATENUAR', 'Never': 'Nunca', 'SHOW': 'MOSTRAR', 'Off': 'No',
    'during playback': 'al reproducir', 'cycle cities': 'rotar ciudades', 'every': 'cada', 'Tour (all cards)': 'Recorrido (todas)', 'Blank (screen off)': 'Negro (pantalla apagada)', 'PC screensaver': 'Salvapantallas PC', 'NASA photos': 'Fotos de la NASA', 'VU meter': 'Vúmetro', 'Cover art': 'Carátula',
    '3D maze': 'Laberinto 3D', 'Pipes': 'Tubos', 'Starfield': 'Estrellas', 'Matrix rain': 'Lluvia Matrix', 'Random': 'Al azar', 'API key': 'Clave API', 'API secret': 'Secreto API',
    'SYSTEM': 'SISTEMA', 'FIRMWARE (.bin)': 'FIRMWARE (.bin)', 'Upload & reboot': 'Subir y reiniciar', 'Reboot': 'Reiniciar',
    'Calibrate touch': 'Calibrar pantalla', 'Tap the crosses on the device screen.': 'Toca las cruces en la pantalla del equipo.',
    'YES': 'SÍ', 'Reboot the device?': '¿Reiniciar el equipo?', 'Rebooting...': 'Reiniciando...',
    'Flash %s (%d KB) and reboot?': '¿Grabar %s (%d KB) y reiniciar?', 'Done, rebooting. Reload in ~20 s.': 'Listo, reiniciando. Recarga en ~20 s.',
    'Weather station': 'Estación del clima', 'Analog + calendar': 'Analógico + calendario', 'News ticker': 'Cinta de noticias',
    'News ticker (add a feed first)': 'Cinta de noticias (agrega una fuente)',
    'Clock': 'Reloj', 'CLOCK': 'RELOJ', 'TIME': 'HORA', 'SYNC': 'SINC', 'SKIN': 'ESTILO', '24-hour': '24 horas',
    'TIME ZONE': 'ZONA HORARIA', 'NTP SERVER': 'SERVIDOR NTP', 'Auto (home city)': 'Auto (ciudad de inicio)',
    'Custom POSIX...': 'POSIX propio...', 'POSIX TZ, e.g. CET-1CEST,M3.5.0,M10.5.0/3': 'TZ POSIX, ej. CET-1CEST,M3.5.0,M10.5.0/3',
    'not set yet': 'sin hora aún', 'waiting': 'esperando', 'ALARMS': 'ALARMAS', 'SOUND': 'SONIDO',
    'Label': 'Nombre', 'Save': 'Guardar', 'Cancel': 'Cancelar', 'Tone only': 'Solo tono', 'TONE': 'TONO', 'Classic': 'Clásico', 'Chime': 'Campana', 'Buzzer': 'Zumbador', 'No sound': 'Sin sonido', 'Reminder text (shown when it rings)': 'Texto del recordatorio (se muestra al sonar)', 'on': 'activa', 'No alarms yet.': 'No hay alarmas.',
    'Once': 'Una vez', 'Every day': 'Todos los días', 'Weekdays': 'Lun a vie', 'Weekends': 'Fines de semana',
    'No day ticked: the alarm rings once. Without Wi-Fi or a station it rings its tone; over music already playing, the tone rings and the music ducks.': 'Sin días marcados suena una vez. Sin Wi-Fi o sin emisora suena su tono; si ya hay música, suena el tono y la música baja.',
    'Upload failed': 'Falló la subida',
    'SLEEP TIMER': 'TEMPORIZADOR DE SUEÑO', 'POWER OFF IN': 'SE APAGA EN', 'IN (MIN)': 'EN (MIN)', 'AT': 'A LAS', 'Start': 'Iniciar', 'Power off now': 'Apagar ya', 'Power off now?': '¿Apagar ahora?',
    'At the end the music fades out over 30 seconds, stops, and the board sleeps with the screen dark, using almost no power. Tap the screen or press the knob to wake it (it starts again, a few seconds).': 'Al final la música baja durante 30 segundos, se detiene y la placa duerme con la pantalla apagada, casi sin consumo. Toca la pantalla o pulsa la perilla para despertar (arranca de nuevo, unos segundos).',
    'WEB CONSOLE LOGIN': 'INGRESO A LA CONSOLA', 'Log in': 'Entrar', 'LOG OUT': 'SALIR', 'Wrong password.': 'Clave incorrecta.',
    'WEB LOGIN': 'ACCESO WEB', 'ADMIN PASSWORD': 'CLAVE ADMIN', 'USER PASSWORD': 'CLAVE USUARIO', 'Set': 'Poner',
    'empty = no user login': 'vacía = sin usuario', 'Saved. This browser stays logged in (LOG OUT, top right, to try it); other browsers have to log in again.': 'Guardada. Este navegador sigue adentro (SALIR, arriba a la derecha, para probarla); los demás deben volver a entrar.',
    'Type a new password first.': 'Escribe primero la clave nueva.',
    'set: type a new one to change it': 'puesta: escribe otra para cambiarla', 'not set: the console is open': 'sin clave: la consola está abierta',
    'set: type a new one, or Set it empty to remove it': 'puesta: escribe otra, o Poner vacía para quitarla',
    'Without an admin password anyone on the network has full access. The user password can play, pick podcasts, EQ and alarms, but cannot delete or change the system.':
      'Sin clave de admin cualquiera en la red tiene acceso total. La clave de usuario puede reproducir, elegir podcasts, EQ y alarmas, pero no borrar ni cambiar el sistema.', 'Uploading (playback stopped)...': 'Subiendo (reproducción detenida)...',
  },
};
let dict = {};
const t = s => dict[s] ?? s;
const tf = (s, ...args) => t(s).replace(/%[sd]/g, () => args.shift());
const tAge = a => a.includes(' ') ? a.replace(/ (\S+)$/, (_, m) => ' ' + t(m)) : t(a);  // "now", "5m", "12 Jan"
const flagEmoji = cc => /^[A-Z]{2}$/i.test(cc || '') ? String.fromCodePoint(...[...cc.toUpperCase()].map(c => 127397 + c.charCodeAt())) : '';
function translatePage() {
  const walk = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
  for (let n; (n = walk.nextNode());) {
    const key = n.nodeValue.trim();
    if (key && dict[key]) n.nodeValue = n.nodeValue.replace(key, dict[key]);
  }
  document.querySelectorAll('[placeholder], [title]').forEach(el => {
    if (dict[el.placeholder]) el.placeholder = dict[el.placeholder];
    if (dict[el.title]) el.title = dict[el.title];
  });
}

const row = (num, name, meta, extra = '', cls = '') =>
  `<div class="row ${cls}">${num ? `<span class="num">${num}.</span>` : ''}<span class="name">${esc(name)}</span><span class="meta">${meta}</span>${extra}</div>`;

// ------------------------------------------------------------------------------------------------- tabs
let tab = 'player';
$('tabs').onclick = e => {
  const b = e.target.closest('[data-tab]');
  if (!b) return;
  if (tab === 'news' && b.dataset.tab !== 'news') api('/api/news', { cmd: 'viewed' });  // leaving the headlines counts as read, as on the device
  tab = b.dataset.tab;
  document.querySelectorAll('#tabs .btn').forEach(x => x.classList.toggle('on', x === b));
  document.querySelectorAll('section').forEach(s => s.classList.toggle('show', s.id === tab));
  ({ player: () => { loadEq(); loadSongs(); }, stations: loadStations, playlists: loadPlaylists, podcasts: loadPodcasts, weather: loadWeather, news: loadNews, clock: loadClock, system: loadSettings })[tab]?.();
};

// ----------------------------------------------------------------------------------------------- player
let dev = {}, shownRev = -1;
const player = body => api('/api/player', body).then(poll);
document.querySelectorAll('[data-cmd]').forEach(b => b.onclick = () => player({ cmd: b.dataset.cmd }));
document.querySelectorAll('[data-skip]').forEach(b => b.onclick = () => player({ cmd: 'skip', value: +b.dataset.skip }));
// For sliders that act while they are dragged: the newest value goes out at once, then one request at a time (the device
// has a single server task), at most ten a second. held(): the page's value is newer than what a poll brings. Focus
// doesn't tell: Safari gives a touched slider none, Chrome leaves it there after the drag.
const latest = send => {
  let next, running = false, until = 0;
  const push = async v => {
    next = v; if (running) return;
    running = true;
    while (next !== undefined) { const x = next; next = undefined; await Promise.allSettled([send(x), new Promise(r => setTimeout(r, 100))]); }
    running = false; until = Date.now() + 1500;
  };
  push.held = () => running || Date.now() < until;
  return push;
};
const sendVol = latest(value => api('/api/player', { cmd: 'volume', value })), sendBal = latest(balance => settingsPost({ balance }));
$('vol').oninput = e => {
  $('volv').textContent = e.target.value;
  e.target.style.setProperty('--p', e.target.value + '%');
  sendVol(+e.target.value);
};
// Balance: -100 left .. 100 right. The color follows how far off center it is.
const drawBal = v => {
  $('bal').value = v; $('bal').style.setProperty('--p', Math.abs(v) + '%');
  $('balv').textContent = v ? (v < 0 ? 'L' : 'R') + Math.abs(v) : 'C';
};
$('bal').oninput = e => {
  const v = Math.abs(e.target.value) <= 5 ? 0 : +e.target.value;  // a step to either side is still the center, as on the device: a finger finds it
  drawBal(v); sendBal(v);
};
$('bal').ondblclick = e => { e.target.value = 0; e.target.oninput(e); };
$('time').onclick = () => { showLeft = !showLeft; localStorage.setItem('timeLeft', showLeft ? '1' : '0'); poll(); };
$('playUrlBtn').onclick = () => $('playUrl').value && player({ cmd: 'url', url: $('playUrl').value.trim() });

// ---------------------------------------------------------------------------------------------- equalizer
// Same presets as app::EQ_PRESETS; changes go to /api/settings (eq_on, eq_preamp, eq_bands) and apply live.
const EQF = ['60', '170', '310', '600', '1K', '3K', '6K', '12K', '14K', '16K'];
const EQP = { Flat: [0, [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]], Rock: [-3, [5, 3, -2, -4, -1, 2, 5, 6, 6, 6]], Pop: [-2, [-1, 2, 4, 5, 3, 0, -1, -1, -1, -1]],
  Jazz: [-2, [3, 2, 0, 2, -1, -1, 0, 2, 3, 3]], Classical: [0, [0, 0, 0, 0, 0, 0, -4, -4, -4, -6]], Dance: [-4, [7, 5, 2, 0, 0, -3, -4, -4, 0, 0]],
  Bass: [-5, [8, 7, 5, 2, 0, 0, 0, 0, 0, 0]], Treble: [-5, [-6, -6, -6, -2, 1, 5, 8, 9, 9, 9]], Speech: [-1, [-6, -4, 0, 3, 4, 4, 2, 0, -2, -4]],
  Loudness: [-5, [6, 4, 0, 0, -2, 0, -1, 4, 6, 6]] };
let eq = { on: false, preamp: 0, bands: Array(10).fill(0) };
$('eqGrid').innerHTML = ['PREAMP', ...EQF].map((f, i) => `<div class="col eqdash ${i ? i === 10 ? 'ends' : '' : 'pre ends'}"><input type="range" class="eq-range" min="-12" max="12" data-eq="${i - 1}"><span>${f}</span></div>` +
  (i ? '' : '<div class="eqscale"><span>+12db</span><span>+0db</span><span>-12db</span></div>')).join('');
// Custom presets live in settings (eq_presets, up to 8): the dropdown lists them first, as "u:<name>".
let eqUser = [], eqLoaded = '';
const fillPresets = () => {
  $('eqPreset').innerHTML = `<option value="">${t('Presets...')}</option>` +
    eqUser.map(u => `<option value="u:${esc(u.name)}">${esc(u.name)} *</option>`).join('') +
    Object.keys(EQP).map(n => `<option value="${n}">${t(n)}</option>`).join('');
  $('eqDel').hidden = !eqUser.some(u => u.name === eqLoaded);
};
function drawEq() {
  $('eqOn').classList.toggle('on', eq.on);
  document.querySelectorAll('[data-eq]').forEach(r => {
    const i = +r.dataset.eq; r.value = i < 0 ? eq.preamp : eq.bands[i];
    r.style.setProperty('--p', (+r.value + 12) / 24 * 100 + '%');
    r.title = (r.value > 0 ? '+' : '') + r.value + ' dB';
  });
  // Response curve: a grid line per band, the gains joined by lines colored like the slots.
  const line = (x1, y1, x2, y2, c) => `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" style="stroke: ${c}" vector-effect="non-scaling-stroke"/>`;
  const color = db => `color-mix(in srgb, ${db > 0 ? '#E93535' : '#1DD550'} ${Math.abs(db) / 12 * 100}%, #E9D51D)`;
  $('eqCurve').style.opacity = eq.on ? 1 : .5;
  $('eqCurve').innerHTML = eq.bands.map((_, i) => line(i * 20, 0, i * 20, 24, '#565569')).join('') +
    eq.bands.slice(1).map((b, i) => line(i * 20, 12 - eq.bands[i] * .9, i * 20 + 20, 12 - b * .9, color((b + eq.bands[i]) / 2))).join('');
}
const sendEq = latest(body => settingsPost(body)), saveEq = () => sendEq({ eq_on: eq.on, eq_preamp: eq.preamp, eq_bands: eq.bands });
$('eqGrid').oninput = e => { const i = +e.target.dataset.eq; if (i < 0) eq.preamp = +e.target.value; else eq.bands[i] = +e.target.value; drawEq(); saveEq(); };
$('eqOn').onclick = () => { eq.on = !eq.on; drawEq(); saveEq(); };
$('eqFlat').onclick = () => { eq.preamp = 0; eq.bands = Array(10).fill(0); drawEq(); saveEq(); };
$('eqPreset').onchange = e => {
  const v = e.target.value, u = v.startsWith('u:') ? eqUser.find(x => x.name === v.slice(2)) : null;
  const p = u ? [u.preamp, u.bands] : EQP[v]; e.target.value = ''; if (!p) return;
  eqLoaded = u ? u.name : ''; eq = { on: true, preamp: p[0], bands: [...p[1]] }; drawEq(); saveEq(); fillPresets();
};
const saveUser = async () => { await settingsPost({ eq_presets: eqUser }); fillPresets(); };
$('eqSave').onclick = () => {
  const name = (prompt(t('Preset name')) || '').trim().slice(0, 15);  // the device keeps 15 bytes
  if (!name) return;
  const u = { name, preamp: eq.preamp, bands: [...eq.bands] }, i = eqUser.findIndex(x => x.name.toLowerCase() === name.toLowerCase());
  if (i >= 0) eqUser[i] = u; else if (eqUser.length < 8) eqUser.push(u); else return alert(t('Only 8 custom presets: delete one first.'));
  eqLoaded = name; saveUser();
};
$('eqDel').onclick = () => { eqUser = eqUser.filter(x => x.name !== eqLoaded); eqLoaded = ''; saveUser(); };
async function loadEq() { const s = await api('/api/settings'); eqUser = s.eq_presets || []; fillPresets(); eq = { on: !!s.eq_on, preamp: s.eq_preamp || 0, bands: s.eq_bands || Array(10).fill(0) }; drawEq(); }

async function poll() {
  try { dev = await api('/api/status'); } catch { $('state').textContent = t('OFFLINE'); return; }
  if (dev.error) return;  // logged out
  const a = dev.audio, n = dev.now, w = dev.wifi, s = dev.system;
  document.body.dataset.role = s.role; $('logout').hidden = !s.login;
  $('pwAdmin').placeholder = t(s.login ? 'set: type a new one to change it' : 'not set: the console is open');
  $('pwUser').placeholder = t(s.user_login ? 'set: type a new one, or Set it empty to remove it' : 'empty = no user login');
  const active = !['stopped', 'paused', 'error'].includes(a.state);
  $('glyph').innerHTML = a.state === 'paused' ? '&#10074;&#10074;' : active ? '&#9654;' : '&#9632;';
  // a click on the time swaps elapsed for the time left, when the length is known
  $('time').textContent = showLeft && a.duration_ms > a.position_ms ? '-' + clock(Math.ceil((a.duration_ms - a.position_ms) / 1000) * 1000) : clock(a.position_ms);
  $('state').textContent = t(a.state.toUpperCase());
  $('state').className = a.state === 'playing' ? 'green' : a.state === 'error' ? 'red' : active ? 'amber' : 'label';
  const radio = n.mode === 'radio';
  let text = radio ? (n.station >= 0 ? `${n.station + 1}. ` : "") + n.title : n.mode === 'music' && a.title ? a.title : n.title;
  if (a.state === 'error') text += ' - ERROR: ' + a.error;
  else if (a.state === 'reconnecting' && a.error) text += ' - ' + a.error;
  else if (radio && a.title) text += ' - ' + a.title;
  if ($('marquee').textContent !== text) $('marquee').textContent = text;
  marqueeSpeed();
  $('sub').textContent = radio ? `${n.subtitle} ${a.station ? '- ' + a.station : ''}` : n.subtitle;
  $('dur').textContent = a.duration_ms ? `${clock(a.position_ms)} / ${clock(a.duration_ms)}` : '';
  $('kbps').textContent = a.bitrate_kbps ? a.bitrate_kbps + ' kbps' : '--- kbps';
  $('khz').textContent = a.sample_rate ? Math.round(a.sample_rate / 1000) + ' kHz' : '-- kHz';
  $('chan').textContent = !a.channels ? '-----' : a.channels === 1 ? 'MONO' : t('STEREO');
  $('codec').textContent = a.codec || '---';
  $('buf').style.width = a.buffer_percent + '%';
  $('mode').textContent = radio ? 'RADIO' : n.mode === 'music' ? 'SD MUSIC' : 'PODCAST';
  $('speed').hidden = n.mode !== 'podcast';
  if (document.activeElement !== $('speed')) $('speed').value = a.podcast_speed;
  $('fav').classList.toggle('on', radio && n.favorite);
  $('fav').classList.toggle('dis', !radio);
  document.querySelectorAll('.seek').forEach(b => b.classList.toggle('dis', !a.seekable));
  if (!sendVol.held()) {
    $('vol').value = a.volume; $('vol').style.setProperty('--p', a.volume + '%'); $('volv').textContent = a.volume;
  }
  if (!sendBal.held()) drawBal(a.balance || 0);
  $('bal').disabled = !a.external; $('balNote').hidden = a.external; $('bal').title = t(a.external ? 'Double click: center' : 'needs the external stereo output');  // the onboard speaker is mono
  $('wifiMini').textContent = w.state === 'connected' ? `WIFI ${w.rssi}dBm` : t(w.state.toUpperCase());
  $('verMini').textContent = s.version;
  $('wSsid').textContent = w.ssid || '-'; $('wIp').textContent = w.ip || '-'; $('wRssi').textContent = w.state === 'connected' ? w.rssi + ' dBm' : w.state;
  $('sVer').textContent = s.version; $('sSlot').textContent = s.slot;
  if (s.update_progress >= 0) $('updMsg').textContent = s.update_progress < 100 ? tf('Downloading... %d%', s.update_progress) : t('Done, rebooting. Reload in ~20 s.');
  else if (s.update_error && !$('updGo').hidden) { $('updMsg').textContent = s.update_error; }
  $('sHeap').textContent = `${Math.round(s.heap / 1024)} KB (min ${Math.round(s.heap_min / 1024)})`;
  $('sPsram').textContent = (s.psram / 1048576).toFixed(1) + ' MB';
  $('sUp').textContent = clock(s.uptime_s * 1000); $('sSd').textContent = s.data_on_sd ? t('SD CARD') : t('FLASH');
  $('sdEject').hidden = !s.data_on_sd; $('sdUse').hidden = !s.sd || s.data_on_sd;
  const fmt = s.sd_format; $('sdFormat').hidden = !s.sd || fmt === 'running'; if (fmt === 'running') $('sdFmBox').hidden = true;
  $('sdFmStat').textContent = fmt === 'running' ? t('Formatting the card: do not remove it...') : fmt === 'done' ? t('Formatted. Move the data onto it with Use SD card (or answer on the device).') : fmt === 'failed' ? t('Format failed. Try again, or format the card on a computer.') : '';
  if (!s.sd && !s.data_on_sd) $('sdMsg').textContent = t('no card');
  $('sPwr').textContent = s.power === 'battery' ? s.battery_percent + '%' : '5V';
  if (dev.clock) {
    const c = dev.clock;
    $('ckNow').textContent = c.valid ? c.local : t('not set yet');
    $('ckSync').textContent = c.last_sync ? new Date(c.last_sync * 1000).toLocaleTimeString() : t('waiting');
    $('ckZone').textContent = c.zone + (c.auto_zone ? ' ' + t('(auto)') : '');
    const l = c.sleep_left;
    $('slLeft').textContent = l >= 0 ? `${Math.floor(l / 3600)}:${pad2(Math.floor(l / 60) % 60)}:${pad2(l % 60)}` : '--';
    $('slCancel').hidden = !(l >= 0);
  }
  if (n.revision !== shownRev) { shownRev = n.revision; loadQuick(); refreshStations(); }
}

// Songs the radio played: "time, kept, artist - song, station" a line, newest first (songs.tsv on the device).
let songs = [], songsKept = false;
async function loadSongs() {
  const r = await fetch('/api/songs');
  if (!r.ok) return;
  songs = (await r.text()).split('\n').filter(Boolean).map(l => { const [at, kept, song, station] = l.split('\t'); return { at: +at, kept: kept === '1', song, station }; });
  drawSongs();
}
function drawSongs() {
  const when = at => new Date(at * 1000).toLocaleString([], { day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' });
  $('songs').innerHTML = songs.filter(s => !songsKept || s.kept).map(s => row(0, s.song, `${esc(s.station)} ${when(s.at)}`,
    `<button class="btn${s.kept ? ' on' : ''}" data-at="${s.at}" title="${t('Keep this song')}">&#9829;</button>`)).join('') || `<div class="row muted">${t('Nothing here yet: songs show up as the radio plays them.')}</div>`;
}
$('songs').onclick = async e => {
  const b = e.target.closest('[data-at]'), s = b && songs.find(x => x.at === +b.dataset.at);
  if (!s) return;
  const r = await api('/api/songs', { cmd: 'keep', at: s.at, on: !s.kept });
  if (!r.error) { s.kept = !s.kept; drawSongs(); }
};
$('songsKept').onclick = () => { songsKept = !songsKept; $('songsKept').classList.toggle('on', songsKept); drawSongs(); };
$('songsClear').onclick = async () => { if (confirm(t('Clear the list? Kept songs stay.'))) { await api('/api/songs', { cmd: 'clear' }); loadSongs(); } };
$('speed').onchange = e => { player({ cmd: 'speed', value: +e.target.value }); e.target.blur(); };
setInterval(() => tab === 'player' && !document.hidden && $('login').hidden && loadSongs(), 30000);

let quickEpisodes = [], quickPodcast = null, favOnly = localStorage.favOnly === '1';
$('quickFav').classList.toggle('on', favOnly);
$('quickFav').onclick = () => { favOnly = !favOnly; localStorage.favOnly = favOnly ? '1' : '0'; $('quickFav').classList.toggle('on', favOnly); loadQuick(); };
async function loadQuick() {
  const n = dev.now;
  if (n.mode !== 'radio') $('quickCount').textContent = '';
  if (n.mode === 'radio') {
    const list = (await api('/api/stations')).stations || [];
    // ★ Favorites shows only favorites, like the device's Favorites tab; rows keep the station's own number
    const shown = list.map((s, i) => [s, i]).filter(([s]) => !favOnly || s.favorite);
    $('quickCount').textContent = favOnly ? ` ${shown.length}/${list.length}` : '';  // the gaps in the numbers are the filter
    $('quick').innerHTML = shown.map(([s, i]) => row(i + 1, s.name, (s.favorite ? '&#9733; ' : '') + esc(s.genre), '', i === n.station ? 'sel' : '')).join('')
      || (favOnly ? `<div class="row label">${t('No favorites: press FAV while a station plays.')}</div>` : '');
    $('quick').onclick = e => { const r = e.target.closest('.row'); const k = r ? [...r.parentNode.children].indexOf(r) : -1; shown[k] && player({ cmd: 'station', value: shown[k][1] }); };
  } else if (n.mode === 'music') {  // the card's folders are browsed on the device
    $('quick').innerHTML = ''; $('quick').onclick = null;
  } else {
    const p = await api('/api/podcasts');
    quickEpisodes = p.playing_episodes || []; quickPodcast = p.playing_podcast;
    $('quick').innerHTML = quickEpisodes.map((e, i) => row(i + 1, e.title, e.resume_ms ? '&#9654; ' + clock(e.resume_ms) : esc(e.date), '', i === n.episode_index ? 'sel' : e.done ? 'done' : '')).join('');
    $('quick').onclick = e => {
      const r = e.target.closest('.row');
      r && api('/api/podcasts', { cmd: 'play', podcast: quickPodcast, episodes: quickEpisodes, index: [...r.parentNode.children].indexOf(r) }).then(poll);
    };
  }
}

// --------------------------------------------------------------------------------------------- stations
let stations = [], stLoaded = '';  // the list as last read: differs = unsaved edits
function drawStations() {
  $('stTable').innerHTML = stations.map((s, i) => `<tr data-i="${i}">
    <td style="width:24px" class="green" draggable="true">${i + 1}.</td>
    <td><input type="text" data-k="name" value="${esc(s.name)}"></td>
    <td><input type="text" data-k="url" value="${esc(s.url)}"></td>
    <td style="width:90px"><input type="text" data-k="genre" value="${esc(s.genre)}"></td>
    <td style="width:130px"><input type="url" data-k="logo" value="${esc(s.logo || '')}" placeholder="${t('Logo URL (PNG/JPEG)')}"></td>
    <td style="width:20px" class="admin"><button class="check ${s.favorite ? 'on' : ''}" data-act="fav" title="Favorite"></button></td>
    <td style="width:120px;white-space:nowrap"><button class="btn" data-act="play">&#9654;</button><span class="admin"><button class="btn" data-act="up">&uarr;</button><button class="btn" data-act="down">&darr;</button><button class="btn" data-act="del">X</button></span></td></tr>`).join('');
}
async function loadStations() { stations = (await api('/api/stations')).stations || []; stLoaded = JSON.stringify(stations); drawStations(); loadCountries(); }
// Changed on the board or in another tab: read it again, or the next save from this page would undo that.
function refreshStations() {
  const typing = document.activeElement?.tagName === 'INPUT' && $('stTable').contains(document.activeElement);
  if (stations.length && !typing && dragFrom < 0 && JSON.stringify(stations) === stLoaded) loadStations();
}
const showStation = i => $('stTable').rows[i]?.scrollIntoView({ block: 'nearest' });  // a new row may land off screen
$('stTable').oninput = e => { const tr = e.target.closest('tr'); stations[+tr.dataset.i][e.target.dataset.k] = e.target.value; $('stMsg').textContent = t('unsaved changes'); };
$('stTable').onclick = e => {
  const act = e.target.dataset.act; if (!act) return;
  const i = +e.target.closest('tr').dataset.i;
  if (act === 'play') return player({ cmd: 'station', value: i });
  if (act === 'fav') { stations[i].favorite = !stations[i].favorite; drawStations(); return $('stSave').onclick(); }  // kept at once, no SAVE
  if (act === 'del') stations.splice(i, 1);
  if (act === 'up' && i > 0) [stations[i - 1], stations[i]] = [stations[i], stations[i - 1]];
  if (act === 'down' && i < stations.length - 1) [stations[i + 1], stations[i]] = [stations[i], stations[i + 1]];
  drawStations(); $('stMsg').textContent = t('unsaved changes');
};
// Drag a row by its number to reorder; saved on drop. dragFrom stays -1 for other drags (text into a field).
let dragFrom = -1;
$('stTable').ondragstart = e => {
  const td = e.target.closest?.('td[draggable]'); if (!td) return;
  if (document.body.dataset.role === 'user') return e.preventDefault();
  dragFrom = +td.parentNode.dataset.i; e.dataTransfer.setData('text/plain', ''); e.dataTransfer.setDragImage(td.parentNode, 0, 0);
};
$('stTable').ondragover = e => { if (dragFrom >= 0) e.preventDefault(); };
$('stTable').ondrop = e => {
  const tr = e.target.closest('tr'); if (dragFrom < 0 || !tr) return;
  e.preventDefault(); stations.splice(+tr.dataset.i, 0, ...stations.splice(dragFrom, 1)); drawStations(); $('stSave').onclick();
};
$('stTable').ondragend = () => { dragFrom = -1; };
$('stAdd').onclick = () => { stations.push({ name: t('New station'), url: 'http://', genre: '', country: '', favorite: false }); drawStations(); showStation(stations.length - 1); };
$('stSave').onclick = async () => {
  const r = await api('/api/stations', { stations: stations.filter(s => s.url.includes('://')) }, 'PUT');
  $('stMsg').textContent = r.error || t('saved'); loadStations();
};
// Same curated genres as app::RADIO_GENRES; any mix of name, genre, country and order (nothing = most played anywhere).
const GENRES = { Pop: 'pop', Rock: 'rock', Jazz: 'jazz', Classical: 'classical', Electronic: 'electronic', Chillout: 'chillout', Ambient: 'ambient',
  'Hip-hop': 'hip hop', Latin: 'latin', Oldies: 'oldies', '80s': '80s', Metal: 'metal', Country: 'country', Blues: 'blues', Reggae: 'reggae', News: 'news' };
const fillGenres = () => { $('rbTag').innerHTML += Object.entries(GENRES).map(([l, tag]) => `<option value="${tag}">${t(l)}</option>`).join(''); };
let listed = [], found = [], rbOrder = 'popular', rbCountries = false;
$('rbOrder').onclick = e => { const b = e.target.closest('[data-o]'); if (!b) return; rbOrder = b.dataset.o;
  document.querySelectorAll('#rbOrder .btn').forEach(x => x.classList.toggle('on', x === b)); $('rbSearch').onclick(); };
$('rbTag').onchange = $('rbCountry').onchange = $('rbFlac').onchange = () => $('rbSearch').onclick();
$('rbSource').onchange = () => {  // SHOUTcast has no country filter or order: its lists come by listeners
  const sc = !!$('rbSource').value; $('rbCountry').disabled = sc; $('rbOrder').style.display = $('rbFlacBox').style.display = sc ? 'none' : ''; $('rbSearch').onclick(); };
async function loadCountries() {
  if (rbCountries) return; rbCountries = true;
  const r = await api('/api/stations/countries');
  $('rbCountry').innerHTML += (r.countries || []).map(c => `<option value="${esc(c.code)}">${esc(c.name)} (${c.stations})</option>`).join('');
}
$('rbSearch').onclick = async () => {
  const p = new URLSearchParams({ q: $('rbQ').value.trim(), tag: $('rbTag').value, country: $('rbCountry').value, order: rbOrder, source: $('rbSource').value, flac: $('rbFlac').checked ? 1 : 0 });
  $('rbMsg').textContent = t('Searching...'); $('rbList').innerHTML = '';
  const r = await api('/api/stations/search?' + p);
  listed = r.results || [];
  drawFound();
  $('rbMsg').textContent = r.error || tf('%d stations: click one to try it (FAV keeps it), + adds it to the list.', found.length);
};
// Same order as sorted_stations() on the device: FLAC first and no bitrate last, names from their first letter or digit.
const rbRate = s => s.quality === 'FLAC' ? 9999 : +(/ (\d+)$/.exec(s.quality || '') || [0, 0])[1];
const rbName = s => s.name.replace(/^[^\p{L}\p{N}]+/u, '');
function drawFound() {
  const by = $('rbSort').value;
  found = [...listed];
  if (by) found.sort(by === 'rate' ? (a, b) => rbRate(b) - rbRate(a) : (a, b) => rbName(a).localeCompare(rbName(b)));
  $('rbList').innerHTML = found.map((s, i) => row(i + 1, s.name, esc([s.genre, s.country, s.quality].filter(Boolean).join(' - ')),
    `<button class="btn" data-rb="1" data-i="${i}">&#9654;</button><button class="btn" data-rb="0" data-i="${i}">+</button>`)).join('');
}
$('rbSort').onchange = drawFound;
$('rbQ').onkeydown = e => { if (e.key === 'Enter') $('rbSearch').onclick(); };  // a false return would swallow the key
$('rbList').onclick = async e => {
  const b = e.target.closest('[data-rb]'), row = e.target.closest('.row');  // the row itself plays on trial, like the PLAY button
  if (!row) return;
  const i = b ? +b.dataset.i : [...row.parentNode.children].indexOf(row), keep = b ? b.dataset.rb : '1';
  const r = await api('/api/player', { cmd: 'add_station', station: found[i], value: +keep });
  $('rbMsg').textContent = r.error || t(keep === '1' ? 'Playing on trial: FAV keeps it.' : 'Added to the list.');
  poll(); await loadStations(); showStation(stations.findIndex(s => s.url === found[i].url));
};
$('stImport').onchange = async e => {
  const f = e.target.files[0]; if (!f) return;
  const r = await api('/api/stations/import', await f.text());
  $('stMsg').textContent = r.error || tf('%d stations added', r.added); e.target.value = ''; loadStations();
};

// ------------------------------------------------------------------------------------------- playlists
// Named lists of radio streams and SD card files (card-relative paths). Saved as a whole (PUT /api/playlists); the
// device drops what can't play, so the page reloads after a save and says when something went.
let lists = [], plCur = 0;
const isStream = u => /^https?:\/\//i.test(u);
const plMsg = s => { $('plMsg').textContent = s; };
const plDirty = () => plMsg(t('unsaved changes'));
const plItems = () => (lists[plCur] || { items: [] }).items;
function drawPlaylists() {
  plCur = Math.max(0, Math.min(plCur, lists.length - 1));
  $('plSel').innerHTML = lists.map((l, i) => `<option value="${i}">${esc(l.name)} (${l.items.length})</option>`).join('') || `<option>${t('No playlists yet')}</option>`;
  $('plSel').value = plCur;
  $('plName').value = lists[plCur]?.name ?? ''; $('plName').disabled = !lists.length;
  $('plExport').href = '/api/playlists?format=m3u&list=' + plCur;
  $('plTable').innerHTML = plItems().map((it, i) => `<tr data-i="${i}"><td style="width:24px" class="green">${i + 1}.</td>
    <td style="width:30%">${isStream(it.url) ? `<input type="text" data-k="name" value="${esc(it.name)}">` : `<span class="label">${t('FILE')}</span>`}</td>
    <td><input type="text" data-k="url" value="${esc(it.url)}"></td>
    <td style="width:120px;white-space:nowrap"><button class="btn" data-act="play">&#9654;</button><span class="admin"><button class="btn" data-act="up">&uarr;</button><button class="btn" data-act="down">&darr;</button><button class="btn" data-act="del">X</button></span></td></tr>`).join('');
}
async function loadPlaylists() {
  lists = (await api('/api/playlists')).playlists || [];
  const st = (await api('/api/stations')).stations || [];
  $('plStation').innerHTML = st.map((s, i) => `<option value="${i}">${esc(s.name)}</option>`).join('');
  $('plStation').stations = st;
  drawPlaylists();
}
async function savePlaylists() {
  const before = lists.reduce((n, l) => n + l.items.length, 0);
  const r = await api('/api/playlists', { playlists: lists }, 'PUT');
  if (r.error) return plMsg(r.error), false;
  await loadPlaylists();
  const lost = before - lists.reduce((n, l) => n + l.items.length, 0);
  plMsg(lost > 0 ? tf('saved; %d items dropped: they need an http(s) address, or an SD path like Pop/Song.mp3', lost) : t('saved'));
  return true;
}
$('plSel').onchange = e => { plCur = +e.target.value; drawPlaylists(); };
$('plName').oninput = e => { lists[plCur].name = e.target.value; $('plSel').options[plCur].textContent = `${e.target.value} (${plItems().length})`; plDirty(); };
$('plNew').onclick = () => { lists.push({ name: t('New playlist'), items: [] }); plCur = lists.length - 1; drawPlaylists(); plDirty(); $('plName').select(); };
$('plDel').onclick = () => { if (lists.length && confirm(t('Delete this playlist?'))) { lists.splice(plCur, 1); drawPlaylists(); plDirty(); } };
$('plSave').onclick = savePlaylists;
$('plTable').oninput = e => { plItems()[+e.target.closest('tr').dataset.i][e.target.dataset.k] = e.target.value; plDirty(); };
$('plTable').onclick = async e => {
  const act = e.target.dataset.act; if (!act) return;
  const items = plItems(), i = +e.target.closest('tr').dataset.i;
  if (act === 'play') { if (await savePlaylists()) player({ cmd: 'playlist', value: plCur, item: i }); return; }  // the device plays its saved copy
  if (act === 'del') items.splice(i, 1);
  if (act === 'up' && i > 0) [items[i - 1], items[i]] = [items[i], items[i - 1]];
  if (act === 'down' && i < items.length - 1) [items[i + 1], items[i]] = [items[i], items[i + 1]];
  drawPlaylists(); plDirty();
};
function plAdd(item) {
  if (!lists.length) { lists.push({ name: t('New playlist'), items: [] }); plCur = 0; }
  plItems().push(item); drawPlaylists(); plDirty();
}
$('plAddStation').onclick = () => { const s = $('plStation').stations?.[+$('plStation').value]; if (s) plAdd({ url: s.url, name: s.name }); };
$('plAddStream').onclick = () => {
  const url = $('plUrl').value.trim();
  if (!isStream(url)) return plMsg(t('A stream address starts with http:// or https://'));
  plAdd({ url, name: $('plUrlName').value.trim() || url }); $('plUrl').value = $('plUrlName').value = '';
};
$('plAddFile').onclick = () => {
  const path = $('plFile').value.trim().replace(/\\/g, '/').replace(/^\/+/, '');
  if (!path) return;
  plAdd({ url: path, name: '' }); $('plFile').value = '';
};
$('plImport').onchange = async e => {
  const f = e.target.files[0]; if (!f) return;
  const r = await api('/api/playlists/import?name=' + encodeURIComponent(f.name.replace(/\.[^.]*$/, '')), await f.text());
  e.target.value = '';
  if (r.error) return plMsg(r.error);
  await loadPlaylists(); plCur = r.index; drawPlaylists(); plMsg(t('imported'));
};

// --------------------------------------------------------------------------------------------- podcasts
let podList = [], podShow = null, podEpisodes = [], podSubscribed = false, hist = [];
async function loadPodcasts() {
  const p = await api('/api/podcasts');
  if (!podList.searched) { podList = p.subscriptions || []; drawPodList(t('SUBSCRIPTIONS')); }
  hist = p.history || [];
  $('histList').innerHTML = hist.map(h => row(0, h.title, esc(h.podcast || t('radio')) + (h.resume_ms ? ' &#9654;' + clock(h.resume_ms) : ''))).join('');
}
function drawPodList(title) {
  $('podListTitle').textContent = title;
  $('podList').innerHTML = podList.map((p, i) => row(i + 1, p.title, esc(p.author) + (p.subscribed ? ' &#10003;' : ''))).join('') || `<div class="row muted">${t('Nothing here yet: search above.')}</div>`;
}
$('podList').onclick = e => { const r = e.target.closest('.row'); const p = r && podList[[...r.parentNode.children].indexOf(r)]; p && openFeed(p); };
$('podSearch').onclick = async () => {
  const q = $('podQ').value.trim(); if (!q) return;
  $('podMsg').textContent = t('Searching...');
  const r = await api(`/api/podcasts/search?dir=${$('podDir').value}&q=${encodeURIComponent(q)}`);
  podList = r.results || []; podList.searched = true;
  $('podMsg').textContent = r.error || ''; drawPodList(tf('RESULTS FOR "%s"', q.toUpperCase()));
};
$('podQ').onkeydown = e => { if (e.key === 'Enter') $('podSearch').onclick(); };  // a false return would swallow the key
$('podOpen').onclick = () => $('podFeed').value && openFeed({ feed_url: $('podFeed').value.trim(), title: '', author: '', image: '' });
async function openFeed(p) {
  $('podMsg').textContent = t('Loading feed...');
  const r = await api('/api/podcasts/feed?url=' + encodeURIComponent(p.feed_url));
  if (r.error) { $('podMsg').textContent = r.error; return; }
  $('podMsg').textContent = '';
  podShow = { ...r.podcast, title: p.title || r.podcast.title, author: p.author || r.podcast.author, image: p.image || '' };
  podEpisodes = r.episodes; podSubscribed = r.subscribed;
  $('epBox').style.display = '';
  $('epTitle').textContent = `${podShow.title} - ${tf('%d episodes', podEpisodes.length)}`;
  $('epSub').textContent = t(podSubscribed ? 'Unsubscribe' : 'Subscribe');
  $('epSub').classList.toggle('admin', podSubscribed);  // users subscribe, only the admin removes
  $('epList').innerHTML = podEpisodes.map((e, i) => row(i + 1, e.title,
    (e.resume_ms ? `<span class="res"><i style="width:${e.duration_s ? Math.min(100, e.resume_ms / 10 / e.duration_s) : 50}%"></i></span> ` : '') +
    esc(e.date) + (e.duration_s ? ' ' + Math.round(e.duration_s / 60) + 'm' : ''), '', e.done ? 'done' : '')).join('');
  $('epBox').scrollIntoView({ behavior: 'smooth' });
}
$('histList').onclick = e => {
  const r = e.target.closest('.row'), h = r && hist[[...r.parentNode.children].indexOf(r)];
  if (h) player({ cmd: 'history', url: h.url });
};
$('epList').onclick = e => {
  const r = e.target.closest('.row'); if (!r) return;
  api('/api/podcasts', { cmd: 'play', podcast: podShow, episodes: podEpisodes, index: [...r.parentNode.children].indexOf(r) }).then(poll);
};
$('epSub').onclick = async () => {
  await api('/api/podcasts', { cmd: podSubscribed ? 'unsubscribe' : 'subscribe', podcast: podShow });
  podSubscribed = !podSubscribed; $('epSub').textContent = t(podSubscribed ? 'Unsubscribe' : 'Subscribe');
  $('epSub').classList.toggle('admin', podSubscribed);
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
    <div class="rowf"><span class="amber grow">${flagEmoji(c.country)} ${esc(c.name)}${c.country ? ', ' + esc(c.country) : ''}${c.home ? ' &#8962;' : ''}</span>
    ${c.home && wx.home_auto_ip ? '' : `<button class="btn admin" data-rm="${i}">X</button>`}</div>
    ${c.valid ? `<div class="t">${deg(c.temp_c, wx.fahrenheit)}</div><div class="green">${WMO[c.code] ? t(WMO[c.code]) : tf('CODE %s', c.code)}</div>
    <div class="muted">${t('feels')} ${deg(c.feels_c, wx.fahrenheit)} · ${c.humidity}% · ${Math.round(wx.fahrenheit ? c.wind_kmh * 0.621 : c.wind_kmh)} ${wx.fahrenheit ? 'mph' : 'km/h'} · ${esc(c.updated)}</div>
    <div class="muted">${c.days.map(d => `${t(d.dow)} <span class="amber">${Math.round(wx.fahrenheit ? d.hi_c * 9 / 5 + 32 : d.hi_c)}°</span>/${Math.round(wx.fahrenheit ? d.lo_c * 9 / 5 + 32 : d.lo_c)}°`).join(' · ')}</div>`
    : `<div class="muted">${t('no data yet')}</div>`}</div>`).join('') || `<div class="muted">${t('No cities yet.')}</div>`;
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
  $('wxMsg').textContent = t('Searching...');
  const r = await api('/api/weather/search?q=' + encodeURIComponent(q));
  places = r.results || []; $('wxMsg').textContent = r.error || t('Click a place to add it.');
  $('wxResults').innerHTML = places.map((p, i) => row(i + 1, `${p.name}${p.region ? ', ' + p.region : ''}`, flagEmoji(p.country) + ' ' + esc(p.country))).join('');
};
$('wxQ').onkeydown = e => { if (e.key === 'Enter') $('wxSearch').onclick(); };  // a false return would swallow the key
$('wxResults').onclick = async e => {
  const r = e.target.closest('.row'); if (!r) return;
  const res = await api('/api/weather', { cmd: 'add', place: places[[...r.parentNode.children].indexOf(r)] });
  $('wxMsg').textContent = res.error || t('Added; fetching...'); $('wxResults').innerHTML = '';
  loadWeather(); setTimeout(loadWeather, 4000);
};

// ------------------------------------------------------------------------------------------------- news
let news = {};
const safeLink = u => /^https?:\/\//i.test(u || '') ? u : '#';  // feed text is untrusted: no javascript: links
async function loadNews() {
  news = await api('/api/news');
  const feeds = news.feeds || [], items = news.items || [];
  $('nwOn').checked = news.enabled; $('nwFeeds').classList.toggle('muted', !news.enabled);
  $('nwRefresh').value = String(news.refresh_min); $('nwMax').value = String(news.max_items); $('nwMarks').checked = news.mark_new;
  $('nwAdd').classList.toggle('dis', feeds.length >= news.max_feeds);
  $('nwFeeds').innerHTML = feeds.map((f, i) => row(i + 1, f.name,
    (!f.enabled ? t('off') : f.ok ? `&#10003; ${f.items}` : f.fetched ? `<span class="amber">${esc(f.error)}</span>` : '--') + ` <span class="muted">${esc(f.url)}</span>`,
    `<input type="checkbox" data-en="${i}" ${f.enabled ? 'checked' : ''} title="${t('Fetch this feed')}"><button class="btn admin" data-rm="${i}">X</button>`,
    f.enabled ? '' : 'muted')).join('') || `<div class="row muted">${t('No feeds yet: add an RSS or Atom URL above.')}</div>`;
  $('nwTitle').textContent = tf('HEADLINES (%d)', items.length);
  $('nwItems').innerHTML = items.map(it => `<div class="row"><span class="meta"><span class="amber">${esc(it.source.toUpperCase())}</span> ${esc(tAge(it.age))}${news.mark_new && it.fresh ? ` <b class="new">${t('NEW')}</b>` : ''}</span>
    <a href="${esc(safeLink(it.link))}" target="_blank" rel="noopener noreferrer">${esc(it.title)}</a>${it.summary ? `<div class="sum">${esc(it.summary)}</div>` : ''}</div>`).join('')
    || `<div class="row muted">${t('No headlines yet.')}</div>`;
}
$('nwAdd').onclick = async () => {
  const url = $('nwUrl').value.trim(); if (!url) return;
  $('nwMsg').textContent = t('Checking the feed...');
  const r = await api('/api/news', { cmd: 'add', url });
  $('nwMsg').textContent = r.error ? tf('Not added: %s', r.error) : t('Added; fetching headlines...');
  if (!r.error) { $('nwUrl').value = ''; setTimeout(loadNews, 5000); }
  loadNews();
};
$('nwUrl').onkeydown = e => { if (e.key === 'Enter') $('nwAdd').onclick(); };  // a false return would swallow the key
$('nwFeeds').onclick = e => e.target.dataset.rm && confirm(t('Remove this feed?')) && api('/api/news', { cmd: 'remove', index: +e.target.dataset.rm }).then(loadNews);
$('nwFeeds').onchange = e => e.target.dataset.en && api('/api/news', { cmd: 'feed', index: +e.target.dataset.en, enabled: e.target.checked }).then(() => setTimeout(loadNews, 1500));
$('nwOn').onchange = e => settingsPost({ news_enabled: e.target.checked }).then(() => e.target.checked && api('/api/news', { cmd: 'refresh' })).then(() => setTimeout(loadNews, 1500));
$('nwRefresh').onchange = e => settingsPost({ news_refresh_min: +e.target.value });
$('nwMax').onchange = e => settingsPost({ news_max_items: +e.target.value }).then(() => setTimeout(loadNews, 4000));
$('nwMarks').onchange = e => settingsPost({ news_mark_new: e.target.checked }).then(loadNews);
$('nwRefreshNow').onclick = () => {
  $('nwMsg').textContent = t('Refreshing...');
  api('/api/news', { cmd: 'refresh' }).then(() => setTimeout(() => { $('nwMsg').textContent = ''; loadNews(); }, 5000));
};
$('nwRead').onclick = () => api('/api/news', { cmd: 'viewed' }).then(loadNews);
$('nwClear').onclick = () => api('/api/news', { cmd: 'clear' }).then(loadNews);

// ----------------------------------------------------------------------------------------------- system
// The title scrolls at settings.scroll_speed px/s, like the device; the span runs its own width (padding-left 100% included)
let scrollSpeed = 25;
// Measured on every poll: a hidden tab measures 0 (0 s left the text parked off to the right), and the same value is not re-set
const marqueeSpeed = () => {
  const w = $('marquee').offsetWidth, dur = (w / scrollSpeed).toFixed(1) + 's';
  if (w && $('marquee').style.getPropertyValue('--dur') !== dur) $('marquee').style.setProperty('--dur', dur);
};
async function loadSettings() {
  fillPw();
  const s = await api('/api/settings');
  scrollSpeed = s.scroll_speed || 25; marqueeSpeed();
  document.querySelectorAll('[data-set]').forEach(el => {
    const v = s[el.dataset.set];
    if (el.type === 'checkbox') el.checked = !!v; else el.value = v ?? '';
    if (el.type === 'range') el.style.setProperty('--p', el.value + '%');
  });
}
document.querySelectorAll('[data-set]').forEach(el => el.onchange = () => {
  const v = el.type === 'checkbox' ? el.checked : el.type === 'range' || 'num' in el.dataset ? +el.value : el.value;
  settingsPost({ [el.dataset.set]: v });
  if (el.dataset.set === 'scroll_speed') { scrollSpeed = v; marqueeSpeed(); }
});
const sendBright = latest(brightness => settingsPost({ brightness }));
document.querySelector('[data-set=brightness]').oninput = e => { e.target.style.setProperty('--p', e.target.value + '%'); sendBright(+e.target.value); };
$('wScan').onclick = async () => {
  $('wList').innerHTML = `<div class="row">${t('Scanning...')}</div>`;
  const r = await api('/api/wifi/scan');
  $('wList').innerHTML = (r.networks || []).map(n => row(0, n.ssid, `${n.rssi} dBm ${n.secure ? '&#128274;' : t('open')}`)).join('') || `<div class="row">${t('No networks found.')}</div>`;
};
$('wList').onclick = e => { const r = e.target.closest('.row'); if (r?.querySelector('.name')) { $('wName').value = r.querySelector('.name').textContent; $('wPass').focus(); } };
$('wJoin').onclick = async () => {
  const r = await api('/api/wifi', { ssid: $('wName').value, password: $('wPass').value });
  $('wMsg').textContent = r.error || t('Connecting... the device may get a new IP address.');
};
$('reboot').onclick = () => confirm(t('Reboot the device?')) && api('/api/reboot', {}).then(() => $('otaMsg').textContent = t('Rebooting...'));
$('touchCal').onclick = () => api('/api/touch', {}).then(r => $('touchMsg').textContent = r.error || t('Tap the crosses on the device screen.'));
$('sdEject').onclick = () => api('/api/storage', { cmd: 'eject' }).then(r => $('sdMsg').textContent = r.error || t('Ejected: you can remove the card.'));
// Format: the warning shows the card's size and use, then needs FORMAT typed (and the admin password when a login is set).
const mb = n => n >= 1024 ? (n / 1024).toFixed(1) + ' GB' : n + ' MB';
$('sdFormat').onclick = async () => {
  $('sdFmBox').hidden = false; $('sdFmGo').disabled = true; $('sdFmWord').value = $('sdFmPw').value = ''; $('sdFmMsg').textContent = '';
  $('sdFmPw').hidden = !(dev.system || {}).login;
  $('sdFmInfo').textContent = t('Reading the card...');
  const r = await api('/api/storage');
  if (!r.sd) { $('sdFmInfo').textContent = r.error || t('no card'); return; }
  $('sdFmInfo').textContent = tf('This %s card holds %s. Everything on it is erased for good: music, playlists, all folders. The device first keeps its own data in its internal flash.', mb(r.total_mb), mb(r.total_mb - r.free_mb));
  $('sdFmWord').focus();
};
$('sdFmWord').oninput = () => { $('sdFmGo').disabled = $('sdFmWord').value !== 'FORMAT'; };
$('sdFmCancel').onclick = () => { $('sdFmBox').hidden = true; };
$('sdFmGo').onclick = async () => {
  const r = await api('/api/storage', { cmd: 'format', confirm: $('sdFmWord').value, password: $('sdFmPw').value });
  if (r.error) $('sdFmMsg').textContent = r.error; else $('sdFmBox').hidden = true;
};
$('sdUse').onclick = () => api('/api/storage', { cmd: 'use_sd' }).then(r => $('sdMsg').textContent = r.error || t('Moving the data to the card...'));
$('updCheck').onclick = async () => {
  $('updMsg').textContent = t('Checking...'); $('updGo').hidden = $('updNotes').hidden = true;
  const r = await api('/api/update');
  if (r.error) return $('updMsg').textContent = r.error;
  $('updMsg').textContent = r.newer ? tf('%s available (this is %s).', r.latest, r.current) : tf('Up to date (%s).', r.current);
  $('updGo').hidden = !r.newer;
  $('updNotes').textContent = r.notes || ''; $('updNotes').hidden = !r.newer || !r.notes;
};
$('updGo').onclick = async () => {
  if (!confirm(t('Install the update? Playback stops and the device reboots.'))) return;
  const r = await api('/api/update', {});
  $('updMsg').textContent = r.error || t('Downloading...'); $('updGo').hidden = !!r.error;
};
$('otaGo').onclick = () => {
  const f = $('otaFile').files[0]; if (!f) return;
  if (!confirm(tf('Flash %s (%d KB) and reboot?', f.name, Math.round(f.size / 1024)))) return;
  const x = new XMLHttpRequest();
  x.open('POST', '/api/ota');
  x.upload.onprogress = e => { $('otaProg').value = e.loaded * 100 / e.total; };
  x.onload = () => { let j = {}; try { j = JSON.parse(x.responseText); } catch {} $('otaMsg').textContent = j.error || (x.status >= 300 ? 'HTTP ' + x.status : t('Done, rebooting. Reload in ~20 s.')); };
  x.onerror = () => { $('otaMsg').textContent = t('Upload failed'); };
  $('otaMsg').textContent = t('Uploading (playback stopped)...');
  x.send(f);
};

// SD music: the files picked, one at a time, into the folder typed (made if missing; empty = the card's root).
$('muGo').onclick = async () => {
  const files = [...$('muFiles').files], dir = $('muDir').value.trim().replace(/^\/+|\/+$/g, '');
  for (let i = 0; i < files.length; i++) {
    const f = files[i];
    $('muMsg').textContent = tf('Uploading %d of %d: %s', i + 1, files.length, f.name);
    const error = await new Promise(done => {
      const x = new XMLHttpRequest();
      // NFC: a Mac hands names over decomposed (o + combining accent), which the device fonts can't draw
      x.open('POST', `/api/music?path=${encodeURIComponent(dir.normalize('NFC'))}&name=${encodeURIComponent(f.name.normalize('NFC'))}`);
      x.upload.onprogress = e => { $('muProg').value = e.loaded * 100 / e.total; };
      x.onload = () => { let j = {}; try { j = JSON.parse(x.responseText); } catch {} done(j.error || (x.status >= 300 ? 'HTTP ' + x.status : '')); };
      x.onerror = () => done(t('Upload failed'));
      x.send(f);
    });
    if (error) { $('muMsg').textContent = f.name + ': ' + error; return; }
  }
  if (files.length) $('muMsg').textContent = tf('%d files on the card.', files.length);
};

// ------------------------------------------------------------------------------------------------ clock
// Alarms are one settings array (days: bit 0 = Sunday, 0 = once); every change posts the whole list.
const DAYS = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'];
let alarms = [], alEdit = -1, alStations = [];
const pad2 = n => String(n).padStart(2, '0');
const daysText = d => d === 0 ? t('Once') : d === 127 ? t('Every day') : d === 62 ? t('Weekdays') : d === 65 ? t('Weekends')
  : [1, 2, 3, 4, 5, 6, 0].filter(i => d >> i & 1).map(i => t(DAYS[i])).join(' ');
const sleep = body => api('/api/sleep', body).then(r => { $('slMsg').textContent = r.error || ''; poll(); });
document.querySelectorAll('#slPre [data-m]').forEach(b => b.onclick = () => sleep({ minutes: +b.dataset.m }));
$('slAt').onclick = () => sleep({ at: $('slTime').value });
$('slCancel').onclick = () => sleep({ cmd: 'cancel' });
$('slNow').onclick = () => confirm(t('Power off now?')) && sleep({ cmd: 'now' });
$('alDays').innerHTML = [1, 2, 3, 4, 5, 6, 0].map(i => `<label><input type="checkbox" data-day="${i}"> ${t(DAYS[i])}</label>`).join(' ');
async function loadClock() {
  await loadSettings();
  const s = await api('/api/settings');
  $('ckTicker').disabled = !(s.news_feeds || []).length;  // the ticker needs at least one news feed
  $('ckTicker').textContent = t($('ckTicker').disabled ? 'News ticker (add a feed first)' : 'News ticker');
  const zones = s.time_zones || [], known = s.timezone === '' || zones.some(z => z.posix === s.timezone);
  $('ckTz').innerHTML = `<option value="">${t('Auto (home city)')}</option>` +
    zones.map(z => `<option value="${esc(z.posix)}">${esc(z.name)}</option>`).join('') + `<option value="custom">${t('Custom POSIX...')}</option>`;
  $('ckTz').value = known ? s.timezone : 'custom';
  $('ckPosix').value = known ? '' : s.timezone;
  $('ckPosix').style.display = known ? 'none' : '';
  alStations = (await api('/api/stations')).stations || [];
  $('alTone').innerHTML = Object.entries(TONES).map(([id, n]) => `<option value="${id}">${t(n)}</option>`).join('');
  $('alSound').innerHTML = `<option value="-1">${t('Tone only')}</option>` + alStations.map((st, i) => `<option value="${i}">${esc(st.name)}</option>`).join('');
  alarms = s.alarms || [];
  drawAlarms();
}
const TONES = { classic: 'Classic', chime: 'Chime', buzzer: 'Buzzer', none: 'No sound' };  // = settings_json TONE_NAMES
const toneName = id => t(TONES[id] || TONES.classic);
function drawAlarms() {
  $('alList').innerHTML = alarms.map((a, i) => row(0, `${pad2(a.hour)}:${pad2(a.minute)}  ${a.label}`,
    `${esc(daysText(a.days))} - ${esc(a.station_name || toneName(a.tone))}`,
    `<label><input type="checkbox" data-on="${i}" ${a.on ? 'checked' : ''}> ${t('on')}</label><button class="btn" data-del="${i}">&#10005;</button>`,
    i === alEdit ? 'sel' : '')).join('') || `<div class="row">${t('No alarms yet.')}</div>`;
  $('alSave').textContent = alEdit < 0 ? t('Add') : t('Save');
}
const saveAlarms = () => settingsPost({ alarms }).then(r => { alarms = r.alarms || alarms; drawAlarms(); });
$('alList').onclick = e => {
  const on = e.target.dataset.on, del = e.target.dataset.del, r = e.target.closest('.row');
  if (on !== undefined) { alarms[+on].on = e.target.checked; return saveAlarms(); }
  if (del !== undefined) { alarms.splice(+del, 1); alEdit = -1; return saveAlarms(); }
  if (!r || e.target.closest('label')) return;
  alEdit = [...r.parentNode.children].indexOf(r);
  const a = alarms[alEdit];
  $('alTime').value = `${pad2(a.hour)}:${pad2(a.minute)}`;
  $('alLabel').value = a.label;
  document.querySelectorAll('[data-day]').forEach(c => c.checked = !!(a.days >> +c.dataset.day & 1));
  $('alSound').value = String(alStations.findIndex(st => st.url === a.station_url));
  $('alTone').value = a.tone || 'classic';
  drawAlarms();
};
$('alCancel').onclick = () => { alEdit = -1; drawAlarms(); };
$('alSave').onclick = () => {
  const [h, m] = $('alTime').value.split(':').map(Number);
  if (isNaN(h)) return;
  const st = alStations[+$('alSound').value];
  let days = 0;
  document.querySelectorAll('[data-day]').forEach(c => { if (c.checked) days |= 1 << +c.dataset.day; });
  const a = { hour: h, minute: m, days, on: true, label: $('alLabel').value.trim(), station_name: st?.name || '', station_url: st?.url || '',
    tone: $('alTone').value };
  if (alEdit >= 0) alarms[alEdit] = a; else if (alarms.length < 8) alarms.push(a);
  alEdit = -1;
  saveAlarms();
};
$('ckTz').onchange = e => {
  const custom = e.target.value === 'custom';
  $('ckPosix').style.display = custom ? '' : 'none';
  if (!custom) settingsPost({ timezone: e.target.value });
};
$('ckPosix').onchange = e => settingsPost({ timezone: e.target.value.trim() });

// ------------------------------------------------------------------------------------------------ login
$('login').onsubmit = async e => {
  e.preventDefault();
  const r = await api('/api/login', { password: $('loginPw').value });
  if (r.error) { $('loginMsg').textContent = t('Wrong password.'); $('loginPw').select(); return; }
  location.reload();
};
$('logout').onclick = () => api('/api/logout', {}).then(() => location.reload());
// A set password shows as dots (never the real one, the device only keeps a hash); they clear when the field is
// focused, so Set with the dots still there changes nothing, and focus + Set on the empty field removes the user login.
const PW_MASK = '\u2022'.repeat(8);
const fillPw = () => { const s = dev.system || {}; $('pwAdmin').value = s.login ? PW_MASK : ''; $('pwUser').value = s.user_login ? PW_MASK : ''; };
['pwAdmin', 'pwUser'].forEach(id => $(id).onfocus = e => { if (e.target.value === PW_MASK) e.target.value = ''; });
document.querySelectorAll('[data-pw]').forEach(b => b.onclick = async () => {
  const input = $(b.dataset.pw === 'admin' ? 'pwAdmin' : 'pwUser');
  if (input.value === PW_MASK) { $('pwMsg').textContent = t('Type a new password first.'); return; }
  const r = await api('/api/auth', { account: b.dataset.pw, password: input.value });
  await poll(); fillPw();
  $('pwMsg').textContent = r.error || t('Saved. This browser stays logged in (LOG OUT, top right, to try it); other browsers have to log in again.');
});

$('lang').onchange = e => settingsPost({ language: e.target.value }).then(() => location.reload());

(async () => {
  const lang = (await api('/api/settings').catch(() => ({}))).language || 'en';
  dict = LANG[lang] || {};
  document.documentElement.lang = lang;
  $('lang').value = lang;
  translatePage();
  fillPresets();
  fillGenres();
  poll();
  loadEq();
  loadSongs();
  // One at a time (an upload keeps the device's only server task busy, and the waiting polls used up its connections),
  // and none from a tab nobody sees or behind the login box (logging in reloads the page).
  // 10 s: a request that never came back doesn't stop them for good.
  let until = 0;
  setInterval(() => {
    if (document.hidden || !$('login').hidden || Date.now() < until) return;
    until = Date.now() + 10000;
    poll().finally(() => { until = 0; });
  }, 1000);
})();
