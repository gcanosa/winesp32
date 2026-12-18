// UI translations. Keys are the exact English text (without the leading/trailing spaces and LVGL symbols tr()
// strips), so a missing entry just shows English. Keep translations short: buttons and CFG labels have fixed
// widths (CFG row labels 108 px, tab buttons 76-92 px, all in 10 px Montserrat). The title bar buttons (PL, EQ, POD,
// WTH, NEWS, CFG, PLAYER) are the classic player labels and stay untranslated: never add them as keys.
#include "i18n.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <span>

#include "app_config.h"
#include "countries.h"

namespace ui {
namespace {

struct Pair {
    const char *en, *text;
};

constexpr Pair ES[] = {
    // weather card (WMO labels, weekdays, readouts)
    {"WINESP32 WEATHER", "WINESP32 CLIMA"},
    {"NO DATA YET", "SIN DATOS"},
    {"FEELS LIKE %.1f %c", "SENSACI\xC3\x93N %.1f %c"},
    {"WIND", "VIENTO"},
    {"UPDATED", "HORA"},
    {"Locating...", "Ubicando..."},
    {"Add a city in CFG", "Agrega una ciudad en CFG"},
    {"CLEAR SKY", "DESPEJADO"},
    {"PARTLY CLOUDY", "ALGO NUBLADO"},
    {"OVERCAST", "NUBLADO"},
    {"FOG", "NIEBLA"},
    {"DRIZZLE", "LLOVIZNA"},
    {"RAIN", "LLUVIA"},
    {"SNOW", "NIEVE"},
    {"SHOWERS", "CHUBASCOS"},
    {"SNOW SHOWERS", "NEVADAS"},
    {"THUNDERSTORM", "TORMENTA"},
    {"UNKNOWN", "DESCONOCIDO"},
    {"MON", "LUN"},
    {"TUE", "MAR"},
    {"WED", "MI\xC3\x89"},
    {"THU", "JUE"},
    {"FRI", "VIE"},
    {"SAT", "S\xC3\x81" "B"},
    {"SUN", "DOM"},
    // player card
    {"STOPPED", "PARADO"},
    {"CONNECTING", "CONECTANDO"},
    {"BUFFERING", "CARGANDO"},
    {"PLAYING", "SONANDO"},
    {"PAUSED", "PAUSA"},
    {"RECONNECTING", "RECONEXI\xC3\x93N"},
    {"ONBOARD", "INTERNA"},
    {"STEREO", "EST\xC3\x89REO"},
    // shared buttons and messages
    {"Player", "Volver"},
    {"Back", "Volver"},
    {"Loading...", "Cargando..."},
    {"Loading %s...", "Cargando %s..."},
    {"Searching \"%s\"...", "Buscando \"%s\"..."},
    {"Scanning...", "Buscando..."},
    {"Search", "Buscar"},
    {"Scan", "Buscar"},
    {"Close", "Cerrar"},
    {"Open", "Abrir"},
    {"Exit", "Salir"},
    {"Try again", "Reintentar"},
    {"Refresh", "Actualizar"},
    {"Clear", "Borrar"},
    {"Slides", "Carrusel"},
    {"List", "Lista"},
    {"Now", "Ya"},
    {"Add city...", "Agregar..."},
    {"Add feed...", "Agregar..."},
    // CFG
    {"PREFERENCES", "SETUP"},
    {"Display", "Pantalla"},
    {"Weather", "Clima"},
    {"News", "Noticias"},
    {"System", "Sistema"},
    {"STATUS", "ESTADO"},
    {"NETWORK", "RED"},
    {"NOTE", "NOTA"},
    {"Scan & connect...", "Buscar y conectar..."},
    {"Credentials stay in flash, never on the SD card", "Las claves quedan en la flash, nunca en la SD"},
    {"WEB LOGIN", "ACCESO WEB"},
    {"Reset passwords", "Borrar claves"},
    {"Reset web login?", "¿Borrar el acceso web?"},
    {"The Web Console opens without a password until a new one is set. The device restarts.",
     "La consola web abre sin clave hasta que pongas una nueva. El equipo se reinicia."},
    {"Reset", "Borrar"},
    {"SETUP AP", "MODO AP"},
    {"BOARD AP", "AP PROPIO"},
    {"Show password", "Ver clave"},
    {"Board Wi-Fi", "Wi-Fi de la placa"},
    {"PASSWORD", "CLAVE"},
    {"THEN OPEN", "Y ABRIR"},
    {"Scan to join", "Escanea para unirte"},
    {"The board opens this network when no Wi-Fi works. Tap to close.", "La placa abre esta red si ning\xC3\xBAn Wi-Fi funciona. Toca para cerrar."},
    {"OUTPUT", "SALIDA"},
    {"CHANNELS", "CANALES"},
    {"Output and channels apply from the next play", "Salida y canales se aplican al volver a reproducir"},
    {"needs EXT I2S", "requiere EXT I2S"},
    {"ENCODER DIAL", "PERILLA"},
    {"VOLUME", "VOLUMEN"},
    {"STATION", "EMISORA"},
    {"RING BUFFER", "B\xC3\x9A" "FER"},
    {"after reboot", "al reiniciar"},
    {"BRIGHTNESS", "BRILLO"},
    {"SCROLL SPEED", "VELOCIDAD TEXTO"},
    {"SLOW", "LENTA"},
    {"MEDIUM", "MEDIA"},
    {"FAST", "RÁPIDA"},
    {"LANGUAGE", "IDIOMA"},
    {"POWER SOURCE", "ALIMENTACI\xC3\x93N"},
    {"SRC", "TIPO"},
    {"BATTERY", "BATER\xC3\x8D" "A"},
    {"LEVEL", "NIVEL"},
    {"NO CELL DETECTED", "SIN BATER\xC3\x8D" "A"},
    {"Calibrate touch", "Calibrar pantalla"},
    {"Tap the centre of the cross", "Toca el centro de la cruz"},
    {"The taps don't match: again, slowly", "Los toques no coinciden: otra vez, despacio"},
    {"Tap around: the dot should follow. Then Keep.", "Toca la pantalla: el punto debe seguirte. Luego Guardar."},
    {"Keep", "Guardar"},
    {"Not saved", "No se guard\xC3\xB3"},
    {"Goes back by itself in %d s", "Vuelve solo en %d s"},
    {"DIAGNOSTICS", "DIAGN\xC3\x93STICO"},
    {"ABOUT", "ACERCA DE"},
    {"MADE BY", "HECHO POR"},
    {"RADIO  //  PODCASTS  //  WEATHER  //  NEWS", "RADIO  //  PODCASTS  //  CLIMA  //  NOTICIAS"},
    {"Made by", "Hecho por"},
    {"Internet radio, podcasts, weather, news and clocks for the ESP32-S3, with a 90s desktop player look.",
     "Radio por internet, podcasts, clima, noticias y relojes para el ESP32-S3, con estilo de reproductor de los 90."},
    {"UNITS", "UNIDADES"},
    {"REFRESH", "ACTUALIZAR"},
    {"HOME", "UBICACI\xC3\x93N"},
    {"AUTO-IP", "IP AUTO"},
    {"Locate now", "Ubicar"},
    {"HOME CITY", "MI CIUDAD"},
    {"CITY %d", "CIUDAD %d"},
    {"CITIES", "CIUDADES"},
    {"SCREENSAVER", "SALVAPANTALLA"},
    {"OFF", "NO"},
    {"DURING PLAYBACK", "AL REPRODUCIR"},
    {"SCREEN OFF", "APAGAR LCD"},
    {"PIN LOCK", "BLOQUEO PIN"},
    {"SET", "FIJAR"},
    {"ENTER PIN", "INGRESA EL PIN"},
    {"NEW PIN", "NUEVO PIN"},
    {"WRONG PIN", "PIN INCORRECTO"},
    {"DIM", "ATENUAR"},
    {"NEVER", "NUNCA"},
    {"CYCLE CITIES", "ROTAR CIUDADES"},
    {"EVERY", "CADA"},
    {"TOUR", "RECORRIDO"},
    {"HEADLINES", "TITULARES"},
    {"NEW MARKS", "MARCAR NUEVAS"},
    {"FETCH", "DESCARGAR"},
    {"FEEDS", "FUENTES"},
    {"FIRMWARE", "FIRMWARE"},
    {"SLOT", "SLOT"},
    {"%s TESTING", "%s PRUEBA"},
    {"%s VALID", "%s V\xC3\x81LIDO"},
    {"WEB CONSOLE", "CONSOLA WEB"},
    {"OFFLINE", "SIN RED"},
    {"MEMORY", "MEMORIA"},
    {"UPTIME", "ENCENDIDO"},
    {"UPTIME %ud %02u:%02u:%02u", "ENCENDIDO %ud %02u:%02u:%02u"},
    {"STORAGE", "DATOS"},
    {"UPLOAD .BIN FROM THE WEB CONSOLE", "SUBE EL .BIN DESDE LA CONSOLA WEB"},
    {"POWER", "ENERG\xC3\x8D" "A"},
    {"Reboot", "Reiniciar"},
    {"STORE", "DATOS"},
    {"SD CARD", "TARJETA SD"},
    {"Pick a city", "Elige una ciudad"},
    {"City name", "Nombre de la ciudad"},
    {"Feed URL (RSS or Atom)", "URL de la fuente (RSS o Atom)"},
    {"Checking the feed...", "Revisando la fuente..."},
    {"Not added: %s", "No se agreg\xC3\xB3: %s"},
    // PL
    {"PLAYLIST", "LISTA"},
    {"ITEMS", "TOTAL"},
    {"Favorites", "Favoritas"},
    {"Stations", "Emisoras"},
    {"Browse", "Explorar"},
    {"Name", "Nombre"},
    {"Trending", "Tendencia"},
    {"Top voted", "M\xC3\xA1s votadas"},
    {"Anywhere", "Todo el mundo"},
    {"anywhere", "todo el mundo"},
    {"GENRES", "G\xC3\x89NEROS"},
    {"SOURCE", "FUENTE"},
    {"SORT", "ORDEN"},
    {"Default", "Normal"},
    {"Bitrate", "Bitrate"},
    {"SHOUTcast search failed", "Fall\xC3\xB3 la b\xC3\xBAsqueda en SHOUTcast"},
    {"SHOUTcast may have changed its directory. Please report an issue on the WinESP32 GitHub page so it can be looked into.",
     "SHOUTcast puede haber cambiado su directorio. Abre un issue en la p\xC3\xA1gina de GitHub de WinESP32 para investigarlo."},
    {"Classical", "Cl\xC3\xA1sica"},
    {"Electronic", "Electr\xC3\xB3nica"},
    {"Latin", "Latina"},
    {"Oldies", "Del recuerdo"},
    {"80s", "Los 80"},
    {"Country filter", "Filtrar por pa\xC3\xADs"},
    {"(home)", "(tu pa\xC3\xADs)"},
    {"all countries", "todos los pa\xC3\xAD" "ses"},
    {"No subscriptions yet: search in POD.", "Sin suscripciones: busca en POD."},
    {"Music", "M\xC3\xBAsica"},
    {"No SD card.", "Sin tarjeta SD."},
    {"Queue", "Cola"},
    {"LYRICS", "LETRA"},
    {"BACK", "VOLVER"},
    {"LIGHT", "D\xC3\x89" "BIL"},
    {"HEAVY", "FUERTE"},
    {"LOADING %d/%d", "CARGANDO %d/%d"},
    {"NO RADAR DATA", "SIN DATOS DEL RADAR"},
    {"AMBER", "ÁMBAR"},
    {"COVER", "TAPA"},
    {"NEON", "NEÓN"},
    {"BLUE", "AZUL"},
    {"PAPER", "PAPEL"},
    {"LINE", "LÃNEA"},
    {"WORD", "PALABRA"},
    {"Tap the line you hear", "Toca la línea que suena"},
    {"Out of time? Tap the line you hear", "¿Desfasada? Toca la línea que suena"},
    {"Nothing with lyrics is playing.", "No suena nada que tenga letra."},
    {"Looking for the lyrics...", "Buscando la letra..."},
    {"No lyrics for this one.", "No hay letra para esta."},
    {"Songs heard", "Canciones oídas"},
    {"Tap: keep a song. All of them, and a CSV file, in the Web Console.", "Toca: guardar una canción. Todas, y en CSV, en la consola web."},
    {"Nothing yet: songs show up here as the radio plays them.", "Nada aún: las canciones aparecen aquí cuando suenan en la radio."},
    {"Clear queue", "Vaciar la cola"},
    {"Tap: play from here. Long press: remove.", "Toca: reproducir desde aqu\xC3\xAD. Mant\xC3\xA9n pulsado: quitar."},
    {"Clear the queue?", "\xC2\xBFVaciar la cola?"},
    {"Save as playlist", "Guardar como lista"},
    {"Play URL...", "Abrir URL..."},
    {"Find stations", "Buscar emisoras"},
    {"Playing to favorites", "Actual a favoritos"},
    {"Playing from favorites", "Quitar actual de favoritos"},
    {"Remove playing station", "Quitar emisora actual"},
    {"Shuffle: on", "Aleatorio: sí"},
    {"Shuffle: off", "Aleatorio: no"},
    {"Sort stations A-Z", "Ordenar emisoras A-Z"},
    {"Sort the stations by name?", "¿Ordenar las emisoras por nombre?"},
    {"Sort", "Ordenar"},
    {"Stream URL (https://...)", "URL del stream (https://...)"},
    {"Playlists", "Listas"},
    {"Tap: open. Long press: delete.", "Toca: abrir. Mant\xC3\xA9n pulsado: borrar."},
    {"Delete this playlist?", "\xC2\xBF" "Borrar esta lista?"},
    {"Delete", "Borrar"},
    {"No playlists yet. Make them in the Web Console (PLAYLISTS), or save the queue as one.",
     "Sin listas. Cr\xC3\xA9" "alas en la consola web (LISTAS) o guarda la cola como lista."},
    {"Empty: add streams and files in the Web Console (PLAYLISTS).", "Vac\xC3\xAD" "a: a\xC3\xB1" "ade emisoras y archivos en la consola web (LISTAS)."},
    {"STREAM", "EMISORA"},
    {"Long press a file in the Music list to queue it.", "Mant\xC3\xA9n pulsado un archivo de la lista de m\xC3\xBAsica para a\xC3\xB1" "adirlo a la cola."},
    {"No music here: MP3, AAC, M4A, OGG and FLAC files show up, with their folders.", "Sin m\xC3\xBAsica aqu\xC3\xAD: se ven los MP3, AAC, M4A, OGG y FLAC, con sus carpetas."},
    {"No favorites: press FAV while a station plays.", "Sin favoritas: pulsa FAV mientras suena una emisora."},
    {"Hold a station to remove it. Browse picks stay once you press FAV.",
     "Mantén pulsada una emisora para quitarla. Las de Explorar quedan al pulsar FAV."},
    {"Remove this station?", "¿Quitar esta emisora?"},
    {"Power off?", "¿Apagar?"},
    {"The board turns off and the music stops. Tap the screen or press the knob to wake it.",
     "El equipo se apaga y la música se detiene. Toca la pantalla o pulsa la perilla para encenderlo."},
    {"Loading NASA photos...", "Cargando fotos de la NASA..."},
    {"SD card found", "Tarjeta SD encontrada"},
    {"Keep your stations, podcasts and settings on it? Faster saves, no audio gaps.",
     "¿Guardar emisoras, podcasts y ajustes en ella? Más rápido y sin cortes de audio."},
    {"Use SD card", "Usar la SD"},
    {"Not now", "Ahora no"},
    {"It holds newer stations and podcasts. Restart to use them?", "Tiene emisoras y podcasts más nuevos. ¿Reiniciar para usarlos?"},
    {"Restart", "Reiniciar"},
    {"SD card removed", "Tarjeta SD quitada"},
    {"Everything was saved to the internal memory.", "Todo quedó guardado en la memoria interna."},
    {"SD card ejected", "Tarjeta SD expulsada"},
    {"Everything is in the internal memory: you can remove the card now.", "Todo está en la memoria interna: ya puedes quitar la tarjeta."},
    {"Eject SD", "Expulsar SD"},
    {"Use SD", "Usar SD"},
    {"DATA", "DATOS"},
    {"Remove", "Quitar"},
    // POD
    {"Could not load feed: %s", "No se pudo cargar: %s"},
    {"Search podcasts", "Buscar podcasts"},
    {"Feed URL (https://...)", "URL del feed (https://...)"},
    {"%d results", "%d resultados"},
    {"Search a directory, or add a feed by URL.", "Busca en un directorio o agrega un feed por URL."},
    {"SUBSCRIPTIONS", "SUSCRIPCIONES"},
    {"Shows", "Programas"},
    {"Subscribe", "Suscribir"},
    {"Unsubscribe", "Desuscribir"},
    {"%d episodes", "%d episodios"},
    // EQ
    {"EQUALIZER", "ECUALIZADOR"},
    {"FLAT", "PLANO"},
    {"Flat", "Plano"},
    {"Save current...", "Guardar actual..."},
    {"Preset name", "Nombre del preset"},
    {"FULL", "LLENO"},
    {"Bass", "Graves"},
    {"Treble", "Agudos"},
    {"Speech", "Voz"},
    // News
    {"WINESP32 NEWS", "WINESP32 NOTICIAS"},
    {"NEWS // %s", "NOTICIAS // %s"},
    {"NEW", "NUEVO"},
    {"NO FEEDS YET", "SIN FUENTES"},
    {"NEWS OFF", "NOTICIAS APAGADAS"},
    {"Turn FETCH on in CFG > News, or in the Web Console.", "Activa DESCARGAR en CFG > Noticias, o en la Consola Web."},
    {"Add RSS or Atom feeds in CFG > News, or from the Web Console.",
     "Agrega fuentes RSS o Atom en CFG > Noticias, o desde la Consola Web."},
    {"NO HEADLINES", "SIN TITULARES"},
    {"FETCHING...", "BUSCANDO..."},
    {"Headlines appear once Wi-Fi is up and the feeds are read.",
     "Los titulares aparecen cuando hay Wi-Fi y se leen las fuentes."},
    {"NO LINK", "SIN ENLACE"},
    {"SCAN TO READ", "ESCANEA PARA LEER"},
    {"Prev", "Ant."},
    {"Next", "Sig."},
    {"now", "ahora"},
    {"Jan", "Ene"},
    {"Apr", "Abr"},
    {"Aug", "Ago"},
    {"Dec", "Dic"},
    // Clock card, alarms, timer
    {"WINESP32 CLOCK", "WINESP32 RELOJ"},
    {"Sunday", "Domingo"},
    {"Monday", "Lunes"},
    {"Tuesday", "Martes"},
    {"Wednesday", "Mi\xC3\xA9rcoles"},
    {"Thursday", "Jueves"},
    {"Friday", "Viernes"},
    {"Saturday", "S\xC3\xA1" "bado"},
    {"FEELS", "SENS"},
    {"NO WEATHER YET", "SIN CLIMA A\xC3\x9AN"},
    {"OFFICIAL", "OFICIAL"},
    {"LATEST NEWS", "\xC3\x9ALTIMAS NOTICIAS"},
    {"WAITING FOR HEADLINES", "ESPERANDO TITULARES"},
    {"ALARMS", "ALARMAS"},
    {"TIME'S UP", "TIEMPO CUMPLIDO"},
    {"ALARM", "ALARMA"},
    {"SNOOZE %d MIN", "POSPONER %d MIN"},
    {"STOP", "PARAR"},
    {"Alarms", "Alarmas"},
    {"Timer", "Temporizador"},
    {"Setup", "Ajustes"},
    {"Clock", "Reloj"},
    {"NEXT", "PR\xC3\x93X"},
    {"TIMER", "TEMP"},
    {"in %d min", "en %d min"},
    {"in %d h %02d", "en %d h %02d"},
    {"snoozed", "pospuesta"},
    {"NO TIME YET", "SIN HORA A\xC3\x9AN"},
    {"Once", "Una vez"},
    {"Every day", "Todos los d\xC3\xAD" "as"},
    {"Weekdays", "Lun a vie"},
    {"Weekends", "Fines de semana"},
    {"Tone only", "Solo tono"},
    {"TONE", "TONO"},
    {"CLASSIC", "CL\xC3\x81SICO"},
    {"CHIME", "CAMPANA"},
    {"BUZZER", "ZUMBADOR"},
    {"Classic", "Cl\xC3\xA1sico"},
    {"Chime", "Campana"},
    {"Buzzer", "Zumbador"},
    {"No sound", "Sin sonido"},
    {"Reminder text...", "Texto del recordatorio..."},
    {"Reminder text, shown when it rings", "Texto del recordatorio, se muestra al sonar"},
    {"REMINDER", "RECORDATORIO"},
    {"BLANK", "NEGRO"},
    {"PC SAVER", "SALVA PC"},
    {"SHOW", "MOSTRAR"},
    {"MAZE", "LABERINTO"},
    {"PIPES", "TUBOS"},
    {"STARS", "ESTRELLAS"},
    {"RANDOM", "AZAR"},
    {"No alarms yet.", "No hay alarmas."},
    {"New alarm", "Nueva alarma"},
    {"REPEAT", "REPETIR"},
    {"SOUND", "SONIDO"},
    {"No day: rings once.", "Sin d\xC3\xAD" "as: suena una vez."},
    {"Save", "Guardar"},
    {"Cancel", "Cancelar"},
    {"SEC", "SEG"},
    {"Start", "Iniciar"},
    {"The timer runs without Wi-Fi.", "El temporizador anda sin Wi-Fi."},
    {"Sleep", "Dormir"},
    {"IN (MIN)", "EN (MIN)"},
    {"AT", "A LAS"},
    {"Off now", "Apagar ya"},
    {"Then it stops the music and sleeps with the screen dark. Tap the screen or press the knob to wake it.",
     "Luego detiene la m\xC3\xBAsica y duerme con la pantalla apagada. Toca la pantalla o pulsa la perilla para despertar."},
    {"Power off: stops the music and sleeps with the screen dark, using almost no power. Tap the screen or press the knob to wake it (it starts again, a few seconds).",
     "Apagado: detiene la m\xC3\xBAsica y duerme con la pantalla apagada, casi sin consumo. Toca la pantalla o pulsa la perilla para despertar (arranca de nuevo, unos segundos)."},
    {"SKIN", "ESTILO"},
    {"FORMAT", "FORMATO"},
    {"WEATHER", "CLIMA"},
    {"CLOCK", "RELOJ"},
    {"Auto (home city)", "Auto (ciudad de inicio)"},
    {"Custom:", "Propia:"},
    {"TIME ZONE", "ZONA HORARIA"},
    {"NTP SERVER", "SERVIDOR NTP"},
    {"Edit", "Editar"},
    {"NTP server (host name)", "Servidor NTP (nombre de host)"},
    {"SYNC", "SINC"},
    {"WAITING", "ESPERANDO"},
    // Wi-Fi setup
    {"WI-FI SETUP", "CONFIGURAR WI-FI"},
    {"%d dBm  secured", "%d dBm  protegida"},
    {"%d dBm  open", "%d dBm  abierta"},
    {"Password for %s", "Clave de %s"},
    {"Hidden network...", "Red oculta..."},
    {"type name", "escribe el nombre"},
    {"Network name (SSID)", "Nombre de la red (SSID)"},
    {"Password for %s (empty if open)", "Clave de %s (vac\xC3\xAD" "a si es abierta)"},
    {"No networks found. Rescan, or add a hidden one.", "No hay redes. Busca otra vez o agrega una oculta."},
    {"Choose a network", "Elige una red"},
    {"Out of memory, scan not started", "Sin memoria, no se pudo buscar"},
    {"Connected to %s, IP %s", "Conectado a %s, IP %s"},
    {"no answer", "sin respuesta"},
    {"Could not connect to %s: %s", "No se pudo conectar a %s: %s"},
    {"Name or password too long", "Nombre o clave muy largos"},
    {"Connecting to %s...", "Conectando a %s..."},
    {"Connecting...", "Conectando..."},
};

// One table per app::LANGUAGES entry; English needs none.
// ponytail: linear scan, ~200 strcmp per label build; sort + binary search if a language grows past a few hundred.
constexpr std::span<const Pair> TABLES[] = {{}, ES};
static_assert(std::size(TABLES) == std::size(app::LANGUAGES));

int s_lang;

bool is_symbol(std::string_view s, size_t i)  // an LVGL symbol (U+F000..U+F8FF) starts at s[i]
{
    return uint8_t(s[i]) == 0xEF && i + 2 < s.size() && uint8_t(s[i + 1]) >= 0x80 && uint8_t(s[i + 1]) <= 0xA3;
}

}  // namespace

void set_language(std::string_view code)
{
    s_lang = 0;
    for (int i = 0; i < int(std::size(app::LANGUAGES)); i++)
        if (code == app::LANGUAGES[i].code) s_lang = i;
}

int language() { return s_lang; }

std::string tr(std::string_view text)
{
    size_t b = 0, e = text.size();
    while (b < e && (text[b] == ' ' || is_symbol(text, b))) b += text[b] == ' ' ? 1 : 3;
    while (e > b && (text[e - 1] == ' ' || (e >= b + 3 && is_symbol(text, e - 3)))) e -= text[e - 1] == ' ' ? 1 : 3;
    const std::string_view key = text.substr(b, e - b);
    if (key.empty()) return std::string(text);
    for (const Pair &p : TABLES[s_lang])
        if (key == p.en) return std::string(text.substr(0, b)) + p.text + std::string(text.substr(e));
    return std::string(text);
}

std::string trf(const char *format, ...)
{
    const std::string f = tr(format);
    char buf[256];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof buf, f.c_str(), ap);
    va_end(ap);
    return buf;
}

const Country *country(std::string_view code)
{
    if (code.size() != 2) return nullptr;
    const char cc[3] = {char(toupper(uint8_t(code[0]))), char(toupper(uint8_t(code[1]))), 0};
    const Country *end = COUNTRIES + COUNTRY_COUNT;
    const Country *c = std::lower_bound(COUNTRIES, end, cc, [](const Country &x, const char *k) { return strcmp(x.code, k) < 0; });
    return c != end && !strcmp(c->code, cc) ? c : nullptr;
}

const char *country_name(std::string_view code)
{
    const Country *c = country(code);
    return c ? c->names[s_lang] : nullptr;
}

std::string upper(std::string_view s)
{
    std::string out(s);
    for (size_t i = 0; i < out.size(); i++) {
        const uint8_t c = uint8_t(out[i]);
        if (c < 0x80) out[i] = char(toupper(c));
        else if (c == 0xC3 && i + 1 < out.size()) {  // U+00E0..U+00FE -> U+00C0..U+00DE, except ÷ (U+00F7)
            const uint8_t n = uint8_t(out[i + 1]);
            if (n >= 0xA0 && n <= 0xBE && n != 0xB7) out[i + 1] = char(n - 0x20);
            i++;
        }
    }
    return out;
}

}  // namespace ui
