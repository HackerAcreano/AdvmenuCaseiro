/*
 * This file is part of the Advance project.
 *
 * ScreenScraper.fr Integration for AdvanceMENU Plus.
 * Developed for AdvanceMENU Plus by GD Games.
 */

#include "portable.h"
#include <windows.h>
#include <wininet.h>
#include <wincrypt.h>
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <cstdio>
#include <cctype>
#include <cassert>

#include "mconfig.h"
#include "choice.h"
#include "text.h"
#include "event.h"
#include "video.h"
#include "color.h"
#include "common.h"
#include "submenu.h"
#include "play.h"
#include "advance.h"
#include "scraper.h"
#include "oswin.h"

using namespace std;

extern vector<string> ListaEmuladores;

static int g_scraper_running_count = 0;

bool scraper_is_running()
{
	return g_scraper_running_count > 0;
}

void scraper_set_running(bool running)
{
	if (running) {
		++g_scraper_running_count;
		int_idle_0_enable(false);
		int_idle_1_enable(false);
		int_idle_time_reset();
		int_clip_clear_all();
		play_background_stop(PLAY_PRIORITY_BACKGROUND);
		play_background_stop(PLAY_PRIORITY_GAME_BACKGROUND);
	} else {
		if (g_scraper_running_count > 0)
			--g_scraper_running_count;
		if (g_scraper_running_count == 0) {
			event_clear();
			int_idle_time_reset();
			int_idle_0_enable(true);
			int_idle_1_enable(true);
		}
	}
}

class scraper_running_scope {
public:
	scraper_running_scope() {
		scraper_set_running(true);
	}
	~scraper_running_scope() {
		scraper_set_running(false);
	}
};

// =============================================================================
// Estruturas e Constantes
// =============================================================================

#define SCRAPER_CHOICE_DX (40 * int_font_dx_get())

// Credenciais de usuario do ScreenScraper - unicas que devem ser gravadas no advmenu.rc
// screenscraper_user "seu_usuario"
// screenscraper_password "sua_senha"
// As credenciais de desenvolvedor ficam embutidas no codigo (nunca no .rc).
static const char* SCRAPER_SOFT     = "AttractModePlus";
static const char* SCRAPER_DEFAULT_DEV_ID   = "DIGITE AQUI SUA DEV KEY";
static const char* SCRAPER_DEFAULT_DEV_PASS = "DIGITE AQUI SUA API KEY";

struct ScraperMedia {
	string type;
	string parent;
	string url;
	string format;
	string region;
};

struct ScraperGameEntry {
	string rom_name; // sem emulador e sem extensão, ex: "mslug"
	string rom_file; // arquivo com extensão se disponível, ex: "mslug.zip"
	string title;    // título/descrição do jogo
};

// =============================================================================
// Utilitários de String e Caminho
// =============================================================================

static string to_str(int v)
{
	char buf[32];
	snprintf(buf, sizeof(buf), "%d", v);
	return buf;
}

static string trim(const string& s)
{
	size_t start = 0;
	while (start < s.length() && isspace((unsigned char)s[start])) ++start;
	size_t end = s.length();
	while (end > start && isspace((unsigned char)s[end - 1])) --end;
	return s.substr(start, end - start);
}

static string to_upper(const string& s)
{
	string r = s;
	for (size_t i = 0; i < r.length(); ++i)
		r[i] = toupper((unsigned char)r[i]);
	return r;
}

static string to_lower(const string& s)
{
	string r = s;
	for (size_t i = 0; i < r.length(); ++i)
		r[i] = tolower((unsigned char)r[i]);
	return r;
}

static string replace_all(string str, const string& from, const string& to)
{
	if (from.empty()) return str;
	size_t start_pos = 0;
	while ((start_pos = str.find(from, start_pos)) != string::npos) {
		str.replace(start_pos, from.length(), to);
		start_pos += to.length();
	}
	return str;
}

static string clean_api_text(string s)
{
	s = normalize_menu_string(s);

	s = replace_all(s, "\\\"", "\"");
	s = replace_all(s, "\\/", " - ");
	s = replace_all(s, "\\\\", " - ");
	s = replace_all(s, "&amp;", "&");
	s = replace_all(s, "&quot;", "\"");
	s = replace_all(s, "&#039;", "'");
	s = replace_all(s, "&apos;", "'");
	s = replace_all(s, "&lt;", "<");
	s = replace_all(s, "&gt;", ">");
	s = replace_all(s, "&nbsp;", " ");

	// Converte barras normais ou invertidas com espaco para ' - '
	s = replace_all(s, " / ", " - ");
	s = replace_all(s, " \\ ", " - ");

	// Substitui qualquer barra restante ('/' ou '\') por hífen '-'
	for (size_t c = 0; c < s.length(); ++c) {
		if (s[c] == '/' || s[c] == '\\') {
			s[c] = '-';
		} else if (s[c] == '"') {
			s[c] = '\'';
		}
	}

	// Limpa repeticoes como " - - " ou "  " (single-pass)
	s = replace_all(s, " - - ", " - ");

	// Single-pass removal of duplicate spaces
	string result;
	result.reserve(s.length());
	bool prev_space = false;
	for (size_t i = 0; i < s.length(); ++i) {
		if (s[i] == ' ') {
			if (!prev_space) {
				result += ' ';
				prev_space = true;
			}
		} else {
			result += s[i];
			prev_space = false;
		}
	}
	s = result;

	s = normalize_menu_string(s);

	return trim(s);
}

static string get_dir(const string& path)
{
	size_t p = path.find_last_of("/\\");
	if (p == string::npos) return ".";
	return path.substr(0, p);
}

static string path_join(const string& dir, const string& file)
{
	if (dir.empty()) return file;
	if (file.empty()) return dir;
	char last = dir[dir.length() - 1];
	if (last == '\\' || last == '/') {
		return dir + file;
	}
	return dir + "\\" + file;
}

static bool os_file_exists(const string& full_path)
{
	if (full_path.empty()) return false;
	DWORD attr = GetFileAttributesA(full_path.c_str());
	return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

static bool file_exists_media(const string& dir, const string& base,
                              const char* ext1,
                              const char* ext2 = 0,
                              const char* ext3 = 0,
                              const char* ext4 = 0,
                              const char* ext5 = 0,
                              const char* ext6 = 0)
{
	if (dir.empty() || base.empty()) return false;

	string clean = base;
	size_t dot = clean.rfind('.');
	if (dot != string::npos) {
		clean = clean.substr(0, dot);
	}

	const char* exts[6] = { ext1, ext2, ext3, ext4, ext5, ext6 };
	for (int i = 0; i < 6; ++i) {
		if (exts[i] && *exts[i]) {
			if (os_file_exists(path_join(dir, base + "." + exts[i]))) return true;
			if (clean != base && os_file_exists(path_join(dir, clean + "." + exts[i]))) return true;
		}
	}
	return false;
}

static void ensure_dir_exists(const string& full_path)
{
	if (full_path.empty()) return;
	char tmp[1024];
	strncpy(tmp, full_path.c_str(), sizeof(tmp) - 1);
	tmp[sizeof(tmp) - 1] = 0;
	for (int i = 0; tmp[i]; ++i) {
		if (tmp[i] == '/') tmp[i] = '\\';
	}
	for (char* p = tmp + 1; *p; ++p) {
		if (*p == '\\') {
			*p = 0;
			CreateDirectoryA(tmp, NULL);
			*p = '\\';
		}
	}
	CreateDirectoryA(tmp, NULL);
}

static void split_paths(const string& str, vector<string>& list)
{
	list.clear();
	size_t start = 0;
	while (start < str.length()) {
		size_t end = str.find(';', start);
		if (end == string::npos) end = str.length();
		string p = trim(str.substr(start, end - start));
		if (!p.empty()) list.push_back(p);
		start = end + 1;
	}
}

static string resolve_emu_path(const emulator* emu, const string& raw_user_path, const string& config_resolved_path)
{
	// Se raw_user_path foi configurado pelo usuário no advmenu.rc, resolvemos relativo a exe_dir_get()
	string p = trim(raw_user_path);
	if (!p.empty() && p != "none") {
		string ref_dir = emu ? emu->exe_dir_get() : "";
		string abs_internal = list_abs(list_import(p), ref_dir);
		return trim(cpath_export(abs_internal));
	}
	// Fallback para config_resolved_path calculado pelo AdvanceMENU
	if (!config_resolved_path.empty() && config_resolved_path != "none") {
		return trim(cpath_export(config_resolved_path));
	}
	return "";
}

static string url_encode(const string& s)
{
	string res;
	for (size_t i = 0; i < s.length(); ++i) {
		unsigned char c = (unsigned char)s[i];
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
			res += c;
		} else if (c == ' ') {
			res += "%20";
		} else {
			char buf[8];
			snprintf(buf, sizeof(buf), "%%%02X", c);
			res += buf;
		}
	}
	return res;
}

// =============================================================================
// Leitura e Validação de Credenciais (ScreenScraper API)
// =============================================================================

static string clean_cred(string s)
{
	s = trim(s);
	while (s.size() >= 2 && ((s[0] == '"' && s[s.size() - 1] == '"') || (s[0] == '\'' && s[s.size() - 1] == '\''))) {
		s = trim(s.substr(1, s.size() - 2));
	}
	return s;
}

// =============================================================================
// Compatibilidade com credenciais DPAPI legadas (somente leitura)
// Novas credenciais sao sempre gravadas em texto puro no advmenu.rc.
// =============================================================================

static const char* CRED_DPAPI_PREFIX = "dpapi:";

static int cred_hex_digit(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return -1;
}

static bool cred_hex_decode(const string& hex, vector<BYTE>& out)
{
	out.clear();
	if ((hex.length() % 2) != 0)
		return false;
	out.reserve(hex.length() / 2);
	for (size_t i = 0; i < hex.length(); i += 2) {
		int hi = cred_hex_digit(hex[i]);
		int lo = cred_hex_digit(hex[i + 1]);
		if (hi < 0 || lo < 0)
			return false;
		out.push_back((BYTE)((hi << 4) | lo));
	}
	return true;
}

// Descriptografa valores legados com prefixo "dpapi:" lidos do advmenu.rc.
// Valores em texto puro sao retornados sem alteracao.
string scraper_credentials_decode(const string& stored)
{
	const size_t prefix_len = 6;
	if (stored.compare(0, prefix_len, CRED_DPAPI_PREFIX) != 0)
		return stored;

	vector<BYTE> data;
	if (!cred_hex_decode(stored.substr(prefix_len), data) || data.empty())
		return "";

	DATA_BLOB in_blob;
	DATA_BLOB out_blob;
	in_blob.pbData = &data[0];
	in_blob.cbData = (DWORD)data.size();
	out_blob.pbData = NULL;
	out_blob.cbData = 0;

	if (!CryptUnprotectData(&in_blob, NULL, NULL, NULL, NULL,
	                        CRYPTPROTECT_UI_FORBIDDEN, &out_blob) || !out_blob.pbData) {
		return "";
	}

	string plain;
	plain.assign((const char*)out_blob.pbData, (size_t)out_blob.cbData);
	LocalFree(out_blob.pbData);
	return plain;
}

static bool is_auth_successful(const string& json)
{
	if (json.empty()) return false;
	if (json.find("\"ssuser\"") != string::npos) return true;
	if (json.find("\"success\"") != string::npos && json.find("true") != string::npos) return true;
	return false;
}

static bool is_success_response(const string& json)
{
	if (json.empty()) return false;
	if (json.find("\"ssuser\"") != string::npos) return true;
	if (json.find("\"jeu\"") != string::npos) return true;
	if (json.find("\"success\"") != string::npos && json.find("true") != string::npos) return true;
	return false;
}

static string read_tag_from_rc(const string& tag)
{
	const char* home_rc = file_config_file_home("advmenu.rc");
	string rc_file = (home_rc && *home_rc) ? home_rc : "advmenu.rc";

	ifstream in(rc_file.c_str(), ios::in | ios::binary);
	if (!in.good()) return "";

	string line;
	string result = "";
	while (getline(in, line)) {
		if (!line.empty() && line[line.length() - 1] == '\r')
			line.erase(line.length() - 1);
		string t = trim(line);
		if (t.empty() || t[0] == '#') continue;

		if (t.compare(0, tag.length(), tag) == 0) {
			size_t len = tag.length();
			if (t.length() == len || t[len] == ' ' || t[len] == '\t') {
				string rest = trim(t.substr(len));
				result = clean_cred(rest);
			}
		}
	}
	in.close();
	return result;
}

static bool read_credentials_from_rc(string& user, string& pass)
{
	user = clean_cred(scraper_credentials_decode(read_tag_from_rc("screenscraper_user")));
	pass = clean_cred(scraper_credentials_decode(read_tag_from_rc("screenscraper_password")));
	return (!user.empty() && !pass.empty());
}

static bool scraper_credentials_get(const config_state& rs, string& user, string& pass)
{
	// rs.screenscraper_user/password sao mantidos em texto puro na memoria
	// (mconfig.cc le o valor do advmenu.rc, decodificando apenas dpapi: legado).
	user = clean_cred(rs.screenscraper_user);
	pass = clean_cred(rs.screenscraper_password);

	// Se estiver vazio em rs, consulta diretamente o advmenu.rc (e nenhum outro lugar)
	if (user.empty() || pass.empty()) {
		string rc_user, rc_pass;
		read_credentials_from_rc(rc_user, rc_pass);
		if (user.empty()) user = clean_cred(rc_user);
		if (pass.empty()) pass = clean_cred(rc_pass);
	}

	return (!user.empty() && !pass.empty());
}

bool scraper_has_credentials(const config_state& rs)
{
	string u, p;
	return scraper_credentials_get(rs, u, p);
}

// Obtém as credenciais de desenvolvedor embutidas no código.
// Variáveis de ambiente podem substituí-las em tempo de execução, mas nada
// é lido nem gravado no advmenu.rc (apenas as credenciais do usuário vão para o .rc).
static void scraper_dev_credentials_get(string& devid, string& devpass)
{
	devid = SCRAPER_DEFAULT_DEV_ID;
	devpass = SCRAPER_DEFAULT_DEV_PASS;

	char* env_devid = getenv("SCRAPER_DEV_ID");
	char* env_devpass = getenv("SCRAPER_DEV_PASS");
	if (env_devid && *env_devid)
		devid = clean_cred(env_devid);
	if (env_devpass && *env_devpass)
		devpass = clean_cred(env_devpass);
}

// =============================================================================
// Gerenciamento dos Arquivos de Texto da API (Scraper/screenscraper.fr)
// =============================================================================

static const char* DEFAULT_PLATFORMS_DATA =
"32X;19\n"
"3DO;29\n"
"3DS;17\n"
"AMIGA;64\n"
"AMSTRAD CPC;65\n"
"APPLE II;86\n"
"ARCADE;75\n"
"ATARI 2600;26\n"
"ATARI 5200;40\n"
"ATARI 7800;41\n"
"ATARI JAGUAR;27\n"
"ATARI JAGUAR CD;171\n"
"ATARI LYNX;28\n"
"ATOMISWAVE;53\n"
"C64;66\n"
"CAPCOM PLAY SYSTEM;6\n"
"CAPCOM PLAY SYSTEM 2;7\n"
"CAPCOM PLAY SYSTEM 3;8\n"
"CD-I;133\n"
"CHANNEL F;80\n"
"COLECOVISION;48\n"
"COMMODORE 64;66\n"
"COMMODORE AMIGA;64\n"
"CPC;65\n"
"CPS1;6\n"
"CPS2;7\n"
"CPS3;8\n"
"DAPHNE;49\n"
"DOS;135\n"
"DREAMCAST;23\n"
"FAMICOM;3\n"
"FAMILY COMPUTER DISK SYSTEM;106\n"
"FBA;75\n"
"FBNEO;75\n"
"FDS;106\n"
"GAME & WATCH;52\n"
"GAME BOY;9\n"
"GAME BOY ADVANCE;12\n"
"GAME BOY COLOR;10\n"
"GAME GEAR;21\n"
"GAMEBOY;9\n"
"GAMECUBE;13\n"
"GB;9\n"
"GBA;12\n"
"GBC;10\n"
"GENESIS;1\n"
"INTELLIVISION;115\n"
"JAGUAR;27\n"
"JAGUAR CD;171\n"
"LYNX;28\n"
"MAC OS;146\n"
"MACINTOSH;146\n"
"MAME;75\n"
"MASTER SYSTEM;2\n"
"MEGA DRIVE;1\n"
"MEGA-CD;20\n"
"MEGADRIVE;1\n"
"MS-DOS;135\n"
"MSX;113\n"
"MSX2;116\n"
"N64;14\n"
"NAOMI;56\n"
"NAOMI 2;230\n"
"NDS;15\n"
"NEO GEO;142\n"
"NEO GEO CD;70\n"
"NEO GEO MVS;68\n"
"NEO GEO POCKET;25\n"
"NEO GEO POCKET COLOR;82\n"
"NEOGEO;142\n"
"NES;3\n"
"NGP;25\n"
"NGPC;82\n"
"NINTENDO 3DS;17\n"
"NINTENDO 64;14\n"
"NINTENDO 64DD;122\n"
"NINTENDO DS;15\n"
"NINTENDO ENTERTAINMENT SYSTEM;3\n"
"NINTENDO GAMECUBE;13\n"
"NINTENDO SWITCH;225\n"
"PC ENGINE;31\n"
"PC ENGINE CD;114\n"
"PC-FX;72\n"
"PLAYSTATION;57\n"
"PLAYSTATION 2;58\n"
"PLAYSTATION 3;59\n"
"PLAYSTATION 4;60\n"
"PLAYSTATION 5;284\n"
"PLAYSTATION PORTABLE;61\n"
"PLAYSTATION VITA;62\n"
"POKEMON MINI;211\n"
"PS VITA;62\n"
"PS1;57\n"
"PS2;58\n"
"PS3;59\n"
"PS4;60\n"
"PS5;284\n"
"PSP;61\n"
"PSX;57\n"
"SATELLAVIEW;107\n"
"SATURN;22\n"
"SEGA 32X;19\n"
"SEGA CD;20\n"
"SEGA DREAMCAST;23\n"
"SEGA GAME GEAR;21\n"
"SEGA GENESIS;1\n"
"SEGA MASTER SYSTEM;2\n"
"SEGA MEGA DRIVE;1\n"
"SEGA MODEL 2;54\n"
"SEGA MODEL 3;55\n"
"SEGA SATURN;22\n"
"SEGA SG-1000;109\n"
"SEGA ST-V;69\n"
"SG-1000;109\n"
"SNES;4\n"
"SONY PLAYSTATION;57\n"
"SUPER FAMICOM;4\n"
"SUPER NINTENDO;4\n"
"SUPER NINTENDO ENTERTAINMENT SYSTEM;4\n"
"SUPERGRAFX;105\n"
"SWITCH;225\n"
"TURBOGRAFX 16;31\n"
"TURBOGRAFX-16;31\n"
"TURBOGRAFX-CD;114\n"
"VECTREX;102\n"
"VIRTUAL BOY;11\n"
"VITA;62\n"
"WII;16\n"
"WII U;18\n"
"WINDOWS;138\n"
"WONDERSWAN;45\n"
"WONDERSWAN COLOR;46\n"
"XBOX;32\n"
"XBOX 360;33\n"
"XBOX ONE;34\n";

static const char* DEFAULT_GENRES_DATA =
"Platform;7\n"
"Platform / Shooter Scrolling;2887\n"
"Shoot'em Up;79\n"
"Shoot'em Up / Horizontal;2870\n"
"Shooter;2646\n"
"Shooter / Run and Gun;2903\n";

static const char* DEFAULT_PUBLISHERS_DATA =
"MEGA Enterprise;1737\n"
"Nazca;1813\n"
"Nintendo;286\n"
"SNK;80\n";

static string sanitize_filename(const string& name)
{
	string r = name;
	for (size_t i = 0; i < r.size(); ++i) {
		if (r[i] == '/' || r[i] == '\\' || r[i] == ':' || r[i] == '*' || r[i] == '?' || r[i] == '"' || r[i] == '<' || r[i] == '>' || r[i] == '|') {
			r[i] = '_';
		}
	}
	return r;
}

static string get_scraper_dir()
{
	char exe_path[MAX_PATH];
	if (GetModuleFileNameA(NULL, exe_path, MAX_PATH) != 0) {
		char* last_slash = strrchr(exe_path, '\\');
		if (!last_slash) last_slash = strrchr(exe_path, '/');
		if (last_slash) {
			string base(exe_path, last_slash - exe_path);
			return base + "\\Scraper\\screenscraper.fr";
		}
	}
	return slash_remove(dir_cwd()) + "\\Scraper\\screenscraper.fr";
}

static void load_platforms_file(const string& filename, map<string, int>& plat_map)
{
	plat_map.clear();
	ifstream in(filename.c_str());
	if (!in.good()) return;

	string line;
	while (getline(in, line)) {
		line = trim(line);
		if (line.empty() || line[0] == '#') continue;
		size_t sep = line.find(';');
		if (sep != string::npos) {
			string name = trim(line.substr(0, sep));
			string id_str = trim(line.substr(sep + 1));
			int id = atoi(id_str.c_str());
			if (!name.empty() && id > 0) {
				string up = to_upper(name);
				plat_map[up] = id;
				string clean;
				for (size_t c = 0; c < up.size(); ++c) {
					if (isalnum((unsigned char)up[c])) clean += up[c];
				}
				if (!clean.empty() && plat_map.find(clean) == plat_map.end()) {
					plat_map[clean] = id;
				}
			}
		}
	}
}

static void load_game_id_map(const string& filename, map<string, string>& map_ids)
{
	map_ids.clear();
	ifstream in(filename.c_str());
	if (!in.good()) return;

	string line;
	while (getline(in, line)) {
		line = trim(line);
		if (line.empty() || line[0] == '#') continue;
		size_t sep = line.find(';');
		if (sep != string::npos) {
			string name = trim(line.substr(0, sep));
			string gid = trim(line.substr(sep + 1));
			if (!name.empty() && !gid.empty()) {
				map_ids[to_upper(name)] = gid;
			}
		}
	}
}

static void append_game_id_map(const string& filename, const string& name, const string& gid, map<string, string>& map_ids)
{
	string key = to_upper(trim(name));
	if (key.empty() || gid.empty()) return;
	if (map_ids.find(key) != map_ids.end()) return;

	map_ids[key] = gid;
	ofstream out(filename.c_str(), ios::app);
	if (out.good()) {
		out << trim(name) << ";" << gid << "\n";
	}
}

static string parse_game_id(const string& json)
{
	size_t jeu_pos = json.find("\"jeu\"");
	if (jeu_pos == string::npos) jeu_pos = json.find("\"jeux\"");
	if (jeu_pos == string::npos) return "";

	size_t id_pos = json.find("\"id\"", jeu_pos);
	if (id_pos == string::npos) return "";

	size_t colon = json.find(':', id_pos);
	if (colon == string::npos) return "";

	size_t vstart = json.find_first_not_of(" \t\r\n", colon + 1);
	if (vstart == string::npos) return "";

	if (json[vstart] == '"') {
		size_t vend = json.find('"', vstart + 1);
		if (vend != string::npos) {
			return json.substr(vstart + 1, vend - vstart - 1);
		}
	} else {
		size_t vend = json.find_first_of(",}\r\n ", vstart);
		if (vend != string::npos) {
			return json.substr(vstart, vend - vstart);
		}
	}
	return "";
}

static string parse_game_title(const string& json, const vector<string>& regions_prio)
{
	// 1. Procurar o bloco "noms"
	size_t pos_noms = json.find("\"noms\"");
	if (pos_noms != string::npos) {
		size_t arr_start = json.find('[', pos_noms);
		if (arr_start != string::npos) {
			size_t arr_end = json.find(']', arr_start);
			if (arr_end == string::npos) arr_end = json.length();

			vector<pair<string, string> > name_list;
			size_t cur = arr_start + 1;
			while (cur < arr_end) {
				size_t obj_start = json.find('{', cur);
				if (obj_start == string::npos || obj_start >= arr_end) break;
				size_t obj_end = json.find('}', obj_start);
				if (obj_end == string::npos || obj_end > arr_end) break;

				string obj = json.substr(obj_start, obj_end - obj_start + 1);

				// Extrair region
				string region;
				size_t reg_pos = obj.find("\"region\"");
				if (reg_pos != string::npos) {
					size_t colon = obj.find(':', reg_pos);
					if (colon != string::npos) {
						size_t q1 = obj.find('"', colon);
						if (q1 != string::npos) {
							size_t q2 = obj.find('"', q1 + 1);
							if (q2 != string::npos) {
								region = to_lower(obj.substr(q1 + 1, q2 - q1 - 1));
							}
						}
					}
				}

				// Extrair text
				string text;
				size_t txt_pos = obj.find("\"text\"");
				if (txt_pos != string::npos) {
					size_t colon = obj.find(':', txt_pos);
					if (colon != string::npos) {
						size_t q1 = obj.find('"', colon);
						if (q1 != string::npos) {
							size_t q2 = obj.find('"', q1 + 1);
							while (q2 != string::npos && obj[q2 - 1] == '\\') {
								q2 = obj.find('"', q2 + 1);
							}
							if (q2 != string::npos) {
								text = obj.substr(q1 + 1, q2 - q1 - 1);
							}
						}
					}
				}

				if (!text.empty()) {
					name_list.push_back(make_pair(region, text));
				}
				cur = obj_end + 1;
			}

			// Priorizar regiões configuradas
			for (size_t r = 0; r < regions_prio.size(); ++r) {
				string pr = to_lower(regions_prio[r]);
				for (size_t i = 0; i < name_list.size(); ++i) {
					if (name_list[i].first == pr) {
						return clean_api_text(name_list[i].second);
					}
				}
			}
			if (!name_list.empty()) {
				return clean_api_text(name_list[0].second);
			}
		}
	}

	// 2. Fallback para "nom": { "text": "..." } ou "nom": "..."
	size_t pos_nom = json.find("\"nom\"");
	if (pos_nom != string::npos) {
		size_t colon = json.find(':', pos_nom);
		if (colon != string::npos) {
			size_t next_brace = json.find('{', colon);
			size_t next_quote = json.find('"', colon);
			if (next_brace != string::npos && (next_quote == string::npos || next_brace < next_quote)) {
				size_t txt_pos = json.find("\"text\"", next_brace);
				if (txt_pos != string::npos) {
					size_t colon2 = json.find(':', txt_pos);
					if (colon2 != string::npos) {
						size_t q1 = json.find('"', colon2);
						if (q1 != string::npos) {
							size_t q2 = json.find('"', q1 + 1);
							if (q2 != string::npos) {
								return clean_api_text(json.substr(q1 + 1, q2 - q1 - 1));
							}
						}
					}
				}
			} else if (next_quote != string::npos) {
				size_t q2 = json.find('"', next_quote + 1);
				if (q2 != string::npos) {
					return clean_api_text(json.substr(next_quote + 1, q2 - next_quote - 1));
				}
			}
		}
	}

	return "";
}

// =============================================================================
// Gerenciamento de Listas de Tradução (.lst em xml_dir)
// =============================================================================

static string get_xml_dir(const config_state& rs)
{
	string dir = trim(rs.xml_dir);
	if (dir.empty() || dir == "default") {
		if (GetFileAttributesA(".\\Listas") != INVALID_FILE_ATTRIBUTES) {
			dir = ".\\Listas";
		} else if (GetFileAttributesA("Listas") != INVALID_FILE_ATTRIBUTES) {
			dir = "Listas";
		} else {
			dir = ".\\Listas";
		}
	}
	for (size_t i = 0; i < dir.length(); ++i) {
		if (dir[i] == '/') dir[i] = '\\';
	}
	while (!dir.empty() && (dir[dir.length() - 1] == '\\' || dir[dir.length() - 1] == '/')) {
		dir = dir.substr(0, dir.length() - 1);
	}
	return dir;
}

static bool is_simple_symbol(const string& s)
{
	if (s.empty()) return false;
	for (size_t i = 0; i < s.length(); ++i) {
		unsigned char c = (unsigned char)s[i];
		if (!isalnum(c) && c != '_') return false;
	}
	return true;
}

static void load_lst_file(const string& path, map<string, string>& lst_map, vector<string>& lst_order)
{
	lst_map.clear();
	lst_order.clear();
	ifstream in(path.c_str());
	if (!in.is_open()) return;

	string line;
	while (getline(in, line)) {
		string trimmed = trim(line);
		if (trimmed.empty() || trimmed[0] == '#') continue;

		size_t pos_name = trimmed.find("name ");
		if (pos_name == string::npos) continue;
		size_t name_start = trimmed.find_first_not_of(" \t", pos_name + 5);
		if (name_start == string::npos) continue;

		string rom;
		size_t pos_desc = string::npos;

		if (trimmed[name_start] == '"') {
			// Nome entre aspas: name "007 - agent under fire (usa)"
			size_t q_end = trimmed.find('"', name_start + 1);
			if (q_end == string::npos) continue;
			rom = to_lower(trim(trimmed.substr(name_start + 1, q_end - name_start - 1)));
			pos_desc = trimmed.find("description ", q_end + 1);
		} else {
			// Nome sem aspas: se tiver 'description ' na linha, o nome eh tudo ate 'description '
			size_t desc_tag = trimmed.find("description ", name_start);
			if (desc_tag != string::npos) {
				rom = to_lower(trim(trimmed.substr(name_start, desc_tag - name_start)));
				pos_desc = desc_tag;
			} else {
				size_t name_end = trimmed.find_first_of(" \t)", name_start);
				if (name_end == string::npos) continue;
				rom = to_lower(trim(trimmed.substr(name_start, name_end - name_start)));
				pos_desc = trimmed.find("description ", name_end);
			}
		}

		if (pos_desc == string::npos) continue;
		size_t q1 = trimmed.find('"', pos_desc + 12);
		if (q1 == string::npos) continue;
		size_t q2 = trimmed.rfind('"');
		if (q2 == string::npos || q2 <= q1) continue;

		string desc = trimmed.substr(q1 + 1, q2 - q1 - 1);
		desc = normalize_menu_string(desc);
		// Higieniza qualquer barra ou aspas residuais em desc
		desc = replace_all(desc, "\\/", " - ");
		desc = replace_all(desc, "\\\\", " - ");
		desc = replace_all(desc, " / ", " - ");
		desc = replace_all(desc, " \\ ", " - ");
		for (size_t c = 0; c < desc.length(); ++c) {
			if (desc[c] == '/' || desc[c] == '\\') desc[c] = '-';
			else if (desc[c] == '"') desc[c] = '\'';
		}
		desc = normalize_menu_string(desc);
		desc = trim(desc);
		// Garante que o nome da rom nao possua barras
		for (size_t c = 0; c < rom.length(); ++c) {
			if (rom[c] == '/' || rom[c] == '\\') rom[c] = '_';
		}
		if (!rom.empty() && !desc.empty()) {
			if (is_bios_name(rom) || is_bios_description(desc)) continue;
			if (lst_map.find(rom) == lst_map.end()) {
				lst_order.push_back(rom);
			}
			lst_map[rom] = desc;
		}
	}
	in.close();
}

static void save_lst_file(const string& path, const map<string, string>& lst_map, const vector<string>& lst_order)
{
	ensure_dir_exists(get_dir(path));
	ofstream out(path.c_str(), ios::out | ios::trunc);
	if (!out.is_open()) return;

	for (size_t i = 0; i < lst_order.size(); ++i) {
		string rom = lst_order[i];
		if (is_bios_name(rom)) continue;
		map<string, string>::const_iterator it = lst_map.find(rom);
		if (it != lst_map.end()) {
			string desc = it->second;
			desc = normalize_menu_string(desc);
			// Higieniza barras e aspas que corrompem a sintaxe do AdvanceMENU
			desc = replace_all(desc, "\\/", " - ");
			desc = replace_all(desc, "\\\\", " - ");
			desc = replace_all(desc, " / ", " - ");
			desc = replace_all(desc, " \\ ", " - ");
			for (size_t c = 0; c < desc.length(); ++c) {
				if (desc[c] == '"') desc[c] = '\'';
				else if (desc[c] == '\\' || desc[c] == '/') desc[c] = '-';
			}
			desc = normalize_menu_string(desc);
			desc = trim(desc);
			// Garante que o nome da rom tambem nao possua barras
			for (size_t c = 0; c < rom.length(); ++c) {
				if (rom[c] == '\\' || rom[c] == '/') rom[c] = '_';
			}
			if (is_simple_symbol(rom)) {
				out << "game ( name " << rom << " description \"" << desc << "\" )\n";
			} else {
				out << "game ( name \"" << rom << "\" description \"" << desc << "\" )\n";
			}
		}
	}
	out.close();
}

static void init_scraper_environment()
{
	string sdir = get_scraper_dir();
	ensure_dir_exists(sdir);

	// Se existir a pasta de scraper do Attract Mode, copiar arquivos que faltarem
	string am_dir = "E:\\ATTRACT MODE\\scraper\\screenscraper.fr";
	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA((am_dir + "\\*.*").c_str(), &fd);
	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
				string src = am_dir + "\\" + fd.cFileName;
				string dst = sdir + "\\" + fd.cFileName;
				if (!os_file_exists(dst)) {
					CopyFileA(src.c_str(), dst.c_str(), TRUE);
				}
			}
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}

	// platforms.txt
	string plat_file = sdir + "\\platforms.txt";
	if (!os_file_exists(plat_file)) {
		ofstream out(plat_file.c_str());
		if (out.good()) {
			out << DEFAULT_PLATFORMS_DATA;
		}
	}

	// genres.txt
	string gen_file = sdir + "\\genres.txt";
	if (!os_file_exists(gen_file)) {
		ofstream out(gen_file.c_str());
		if (out.good()) {
			out << DEFAULT_GENRES_DATA;
		}
	}

	// publishers.txt
	string pub_file = sdir + "\\publishers.txt";
	if (!os_file_exists(pub_file)) {
		ofstream out(pub_file.c_str());
		if (out.good()) {
			out << DEFAULT_PUBLISHERS_DATA;
		}
	}
}

// =============================================================================
// Nome Traduzido do Emulador (emulator_name_exibition no advmenu.rc)
// =============================================================================

static string get_emulator_display_name(const string& emu_name)
{
	string disp = emulator_name_exibition_get(emu_name);
	if (!disp.empty()) {
		string translated = trim(disp);
		if (!translated.empty()) {
			return translated;
		}
	}
	return emu_name;
}

// =============================================================================
// Resolução do System ID (ScreenScraper)
// =============================================================================

static int scraper_system_id_get(const string& emu_name)
{
	init_scraper_environment();
	string sdir = get_scraper_dir();
	string plat_file = sdir + "\\platforms.txt";

	map<string, int> plat_map;
	load_platforms_file(plat_file, plat_map);

	string s = to_upper(trim(emu_name));

	// 1. Verifica no mapa do platforms.txt
	if (plat_map.find(s) != plat_map.end()) {
		return plat_map[s];
	}

	// 2. Consulta alias em emulator_name_exibition no advmenu.rc
	string alias = to_upper(trim(get_emulator_display_name(s)));
	if (!alias.empty() && alias != s && plat_map.find(alias) != plat_map.end()) {
		return plat_map[alias];
	}

	// 3. Tentar sem espaços ou caracteres especiais contra platforms.txt
	string clean_s;
	for (size_t i = 0; i < s.size(); ++i) {
		if (isalnum((unsigned char)s[i])) clean_s += s[i];
	}
	if (!clean_s.empty() && plat_map.find(clean_s) != plat_map.end()) {
		return plat_map[clean_s];
	}

	// Tabela embutida padrão
	const char* sys_names[] = {
		"ARCADE", "MAME", "FBA", "FBNEO", "ZINC",
		"CAPCOM", "CPS", "CPS1", "CPS 1",
		"CPS2", "CPS 2",
		"CPS3", "CPS 3",
		"NEOGEO", "NEO GEO", "NEOGEO MVS",
		"NEOGEOCD", "NEO GEO CD",
		"ATOMISWAVE",
		"NAOMI",
		"NAOMI 2", "NAOMI2",
		"SEGAMODEL2", "SEGA MODEL 2", "MODEL 2",
		"SEGAMODEL3", "SEGA MODEL 3", "MODEL 3",
		"TAITOTYPEX", "TAITO TYPE X", "TAITOTYPEX2", "TAITO TYPE X2", "NESICAXLIVE",
		"3DO",
		"PLAYSTATION", "PS1", "PSX", "SONY PLAYSTATION",
		"PLAYSTATION2", "PS2", "PLAY STATION 2",
		"PLAYSTATION3", "PS3", "PLAY STATION 3",
		"PSP", "PLAYSTATION PORTABLE", "PLAY STATION PORTATIL",
		"DREAMCAST", "SEGA DREAMCAST",
		"GAMECUBE", "GAME CUBE", "NINTENDO GAMECUBE",
		"MASTERSYSTEM", "MASTER SYSTEM", "SEGA MASTER SYSTEM",
		"MEGADRIVE", "MEGA DRIVE", "SEGA MEGA DRIVE", "GENESIS", "SEGA GENESIS",
		"SEGA32X", "SEGA 32X", "32X",
		"SATURN", "SEGA SATURN", "SEGASATURNO",
		"GAMEGEAR", "GAME GEAR", "SEGA GAME GEAR",
		"NINTENDO", "NES", "FAMICOM",
		"SUPERNINTENDO", "SUPER NINTENDO", "SNES", "SUPER FAMICOM",
		"NINTENDO64", "NINTENDO 64", "N64",
		"NINTENDOWII", "NINTENDO WII", "WII",
		"NINTENDOWIIU", "NINTENDO WIIU", "WII U", "WIIU",
		"NINTENDO3DS", "NINTENDO 3DS", "3DS",
		"GAMEBOY", "GAME BOY", "GB",
		"GAMEBOYCOLOR", "GAME BOY COLOR", "GBC",
		"GAMEBOYADVANCE", "GAME BOY ADVANCE", "GBA",
		"XBOX",
		"XBOX360", "XBOX 360",
		"PC", "GAMES PC", "WINDOWS", "PC GAMES",
		"ATARI2600", "ATARI 2600",
		"ATARI5200", "ATARI 5200",
		"ATARI7800", "ATARI 7800",
		"JAGUAR", "ATARI JAGUAR",
		"LYNX", "ATARI LYNX"
	};
	int sys_ids[] = {
		75, 75, 75, 75, 75,
		6, 6, 6, 6,
		7, 7,
		8, 8,
		142, 142, 142,
		70, 70,
		53,
		56,
		230, 230,
		54, 54, 54,
		55, 55, 55,
		75, 75, 75, 75, 75,
		29,
		57, 57, 57, 57,
		58, 58, 58,
		59, 59, 59,
		61, 61, 61,
		23, 23,
		13, 13, 13,
		2, 2, 2,
		1, 1, 1, 1, 1,
		19, 19, 19,
		22, 22, 22,
		21, 21, 21,
		3, 3, 3,
		4, 4, 4, 4,
		14, 14, 14,
		16, 16, 16,
		18, 18, 18, 18,
		17, 17, 17,
		9, 9, 9,
		10, 10, 10,
		12, 12, 12,
		32,
		33, 33,
		138, 138, 138, 138,
		26, 26,
		40, 40,
		41, 41,
		27, 27,
		28, 28
	};
	int count = sizeof(sys_ids) / sizeof(sys_ids[0]);

	for (int i = 0; i < count; ++i) {
		if (s == sys_names[i]) return sys_ids[i];
	}
	if (!alias.empty()) {
		for (int i = 0; i < count; ++i) {
			if (alias == sys_names[i]) return sys_ids[i];
		}
	}
	// Padrão caso não reconheça: Arcade (75)
	return 75;
}

// =============================================================================
// Cancelamento Responsivo do Scraper (Suporte completo a 'event_assign voltar')
// =============================================================================

static bool scraper_check_cancel()
{
	int_idle_time_reset();

	// 1. Processar mensagens da janela do Windows
	MSG msg;
	while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}

	// 2. Atualizar hardware de entrada do AdvanceMENU
	keyb_poll();
	joystickb_poll();
	play_poll();
	event_poll();

	// 3. Fila de eventos do AdvanceMENU
	while (event_peek() != 0 && event_peek() != EVENT_NONE) {
		int ev = event_pop();
		if (ev == EVENT_ESCEMULE || ev == EVENT_ESC) {
			return true;
		}
	}

	// 4. Mapeamento de "voltar" configurado no advmenu.rc (EVENT_ESCEMULE)
	// Avalia exatamente as teclas e botões atribuídos em 'event_assign voltar'
	if (event_is_active(EVENT_ESCEMULE)) {
		return true;
	}

	// 5. Mapeamento de "esc" configurado no advmenu.rc (EVENT_ESC)
	if (event_is_active(EVENT_ESC)) {
		return true;
	}

	// 6. Tecla ESC do teclado físico
	if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
		return true;
	}

	return false;
}

static void scraper_wait_release_and_clear()
{
	for (int i = 0; i < 50; ++i) {
		MSG msg;
		while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
		keyb_poll();
		joystickb_poll();
		play_poll();
		event_poll();
		event_clear();

		bool active = event_is_active(EVENT_ESCEMULE) ||
		              event_is_active(EVENT_ESC) ||
		              ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0);
		if (!active) {
			break;
		}
		Sleep(20);
	}
	event_clear();
}

// =============================================================================
// Rede WinINet (HTTPS com Worker Thread Responsivo a Cancelamento)
// =============================================================================

struct HttpTask {
	HINTERNET hInternet;
	string url;
	string dest_path; // Se vazio, salva resposta em response; se preenchido, salva em arquivo
	string response;
	volatile bool success;
	volatile bool done;
	volatile HINTERNET hUrl;
	volatile LONG canceled;

	HttpTask() : hInternet(NULL), success(false), done(false), hUrl(NULL), canceled(0) {}
};

static DWORD WINAPI http_task_worker(LPVOID param)
{
	HttpTask* task = (HttpTask*)param;
	if (!task || !task->hInternet || task->canceled) {
		if (task) {
			task->success = false;
			task->done = true;
		}
		return 0;
	}

	DWORD flags = INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE
	            | INTERNET_FLAG_IGNORE_CERT_CN_INVALID | INTERNET_FLAG_IGNORE_CERT_DATE_INVALID;

	HINTERNET hUrl = InternetOpenUrlA(task->hInternet, task->url.c_str(), NULL, 0, flags, 0);
	if (!hUrl) {
		task->success = false;
		task->done = true;
		return 0;
	}
	// Se o cancelamento ocorreu enquanto InternetOpenUrlA bloqueava, o worker
	// fecha o proprio handle antes de publica-lo (a thread principal nao o ve).
	if (task->canceled) {
		InternetCloseHandle(hUrl);
		task->success = false;
		task->done = true;
		return 0;
	}
	InterlockedExchangePointer((PVOID volatile*)&task->hUrl, hUrl);
	// Se o cancelamento ocorreu entre a verificacao e a publicacao do handle,
	// a thread principal pode ter feito o swap sem encontra-lo; o worker o fecha.
	if (task->canceled) {
		HINTERNET h = (HINTERNET)InterlockedExchangePointer((PVOID volatile*)&task->hUrl, NULL);
		if (h) InternetCloseHandle(h);
		task->success = false;
		task->done = true;
		return 0;
	}

	if (task->dest_path.empty()) {
		// Leitura de texto / JSON
		char buf[4096];
		DWORD read = 0;
		string resp;
		bool read_ok = true;
		while (!task->canceled) {
			if (!InternetReadFile(hUrl, buf, sizeof(buf) - 1, &read)) {
				read_ok = false;
				break;
			}
			if (read == 0)
				break;
			buf[read] = 0;
			resp.append(buf, read);
		}
		if (task->canceled)
			read_ok = false;
		task->response = resp;
		task->success = read_ok && !resp.empty();
	} else {
		// Download de arquivo
		ensure_dir_exists(get_dir(task->dest_path));
		FILE* fp = fopen(task->dest_path.c_str(), "wb");
		if (fp) {
			char buf[8192];
			DWORD read = 0;
			bool ok = true;
			while (!task->canceled) {
				if (!InternetReadFile(hUrl, buf, sizeof(buf), &read)) {
					ok = false;
					break;
				}
				if (read == 0)
					break;
				if (fwrite(buf, 1, read, fp) != read) {
					ok = false;
					break;
				}
			}
			fclose(fp);
			if (task->canceled)
				ok = false;
			task->success = ok;
			if (!ok) {
				remove(task->dest_path.c_str());
			}
		} else {
			task->success = false;
		}
	}

	// InterlockedExchangePointer garante que apenas um dos lados
	// (worker ou thread principal no cancelamento) fecha o handle.
	HINTERNET to_close = (HINTERNET)InterlockedExchangePointer((PVOID volatile*)&task->hUrl, NULL);
	if (to_close) {
		InternetCloseHandle(to_close);
	}
	task->done = true;
	return 0;
}

static bool http_run_task(HINTERNET& hInternet, const string& url, const string& dest_path, string& response, bool& out_canceled)
{
	out_canceled = false;
	if (!hInternet) return false;

	if (scraper_check_cancel()) {
		out_canceled = true;
		return false;
	}

	HttpTask task;
	task.hInternet = hInternet;
	task.url = url;
	task.dest_path = dest_path;

	HANDLE hThread = CreateThread(NULL, 0, http_task_worker, &task, 0, NULL);
	if (!hThread) {
		return false;
	}

	// Loop responsivo: verifica comando voltar/cancelar a cada 15ms
	while (!task.done) {
		if (scraper_check_cancel()) {
			out_canceled = true;
			break;
		}
		if (WaitForSingleObject(hThread, 15) == WAIT_OBJECT_0) {
			break;
		}
	}

	if (out_canceled) {
		// Sinalizar cancelamento antes de fechar os handles
		InterlockedExchange(&task.canceled, 1);
		// Fechar hUrl para abortar imediatamente qualquer leitura pendente.
		// O InterlockedExchangePointer evita fechamento duplo do handle.
		HINTERNET hUrlToClose = (HINTERNET)InterlockedExchangePointer((PVOID volatile*)&task.hUrl, NULL);
		if (hUrlToClose) {
			InternetCloseHandle(hUrlToClose);
		}
		// Fechar hInternet para abortar imediatamente qualquer conexão pendente (InternetOpenUrlA)
		if (hInternet) {
			InternetCloseHandle(hInternet);
			hInternet = NULL;
		}
		// Nao usar TerminateThread (pode vazar recursos do WinINet e deixar o
		// .tmp aberto). O fechamento dos handles aborta as chamadas bloqueantes
		// e os timeouts configurados limitam a espera; aguardamos o worker sair.
		WaitForSingleObject(hThread, INFINITE);
		CloseHandle(hThread);
		if (!dest_path.empty()) {
			remove(dest_path.c_str());
		}
		return false;
	}

	WaitForSingleObject(hThread, INFINITE);
	CloseHandle(hThread);
	response = task.response;
	return task.success;
}

static bool http_get_string(HINTERNET& hInternet, const string& url, string& response, bool& out_canceled)
{
	return http_run_task(hInternet, url, "", response, out_canceled);
}

static bool http_download_file(HINTERNET& hInternet, const string& url, const string& dest_path, bool& out_canceled)
{
	string dummy_resp;
	return http_run_task(hInternet, url, dest_path, dummy_resp, out_canceled);
}

// =============================================================================
// Parser JSON de Mídias
// =============================================================================

static void parse_medias(const string& json, vector<ScraperMedia>& medias)
{
	medias.clear();
	size_t pos = json.find("\"medias\"");
	if (pos == string::npos) return;
	size_t arr_start = json.find('[', pos);
	if (arr_start == string::npos) return;
	size_t arr_end = json.find(']', arr_start);
	if (arr_end == string::npos) arr_end = json.length();

	size_t cur = arr_start + 1;
	while (cur < arr_end) {
		size_t obj_start = json.find('{', cur);
		if (obj_start == string::npos || obj_start >= arr_end) break;
		size_t obj_end = json.find('}', obj_start);
		if (obj_end == string::npos || obj_end > arr_end) break;

		string obj = json.substr(obj_start, obj_end - obj_start + 1);
		ScraperMedia m;

		const char* fields[] = { "type", "parent", "url", "format", "region" };
		string* targets[] = { &m.type, &m.parent, &m.url, &m.format, &m.region };
		for (int f = 0; f < 5; ++f) {
			string key = string("\"") + fields[f] + "\"";
			size_t kp = obj.find(key);
			if (kp != string::npos) {
				size_t colon = obj.find(':', kp);
				if (colon != string::npos) {
					size_t vstart = obj.find('"', colon);
					if (vstart != string::npos && vstart < obj.length()) {
						size_t vend = obj.find('"', vstart + 1);
						if (vend != string::npos) {
							*targets[f] = obj.substr(vstart + 1, vend - vstart - 1);
						}
					}
				}
			}
		}
		if (!m.type.empty() && !m.url.empty()) {
			medias.push_back(m);
		}
		cur = obj_end + 1;
	}
}

static string select_media_url(const vector<ScraperMedia>& medias, const vector<string>& types, const vector<string>& regions)
{
	for (size_t t = 0; t < types.size(); ++t) {
		for (size_t r = 0; r < regions.size(); ++r) {
			for (size_t i = 0; i < medias.size(); ++i) {
				if (medias[i].type == types[t] && medias[i].region == regions[r]) {
					return medias[i].url;
				}
			}
		}
	}
	for (size_t t = 0; t < types.size(); ++t) {
		for (size_t i = 0; i < medias.size(); ++i) {
			if (medias[i].type == types[t]) {
				return medias[i].url;
			}
		}
	}
	return "";
}

// =============================================================================
// Interface Visual (Dashboard e Esmaecimento)
// =============================================================================

static void draw_modal_message(const string& title, const string& msg, const string& subtext, int timeout_seconds = 0)
{
	void* save = int_save();
	int border = int_font_dx_get() / 2;
	int fdy = int_font_dy_get();
	int box_w = int_dx_get() * 80 / 100;
	if (box_w < 540 && int_dx_get() >= 540) box_w = 540;
	int box_h = fdy * 9 + border * 4;
	int box_x = (int_dx_get() - box_w) / 2;
	int box_y = (int_dy_get() - box_h) / 2;

	int_box(box_x, box_y, box_w, box_h, 2, COLOR_CHOICE_TITLE.foreground);
	int_clear(box_x + 2, box_y + 2, box_w - 4, box_h - 4, COLOR_CHOICE_NORMAL.background);

	int_put_filled(box_x + border, box_y + border, box_w - 2 * border, " " + title, COLOR_CHOICE_TITLE);
	int_put(box_x + border, box_y + border + fdy * 3, box_w - 2 * border, msg, COLOR_CHOICE_NORMAL);
	if (!subtext.empty()) {
		int_put(box_x + border, box_y + border + fdy * 5, box_w - 2 * border, subtext, COLOR_CHOICE_SELECT);
	}

	string initial_footer;
	if (timeout_seconds > 0) {
		initial_footer = "Retornando ao menu em " + to_str(timeout_seconds) + "s... (ou pressione [VOLTAR])";
	} else {
		initial_footer = "Pressione [VOLTAR] para continuar...";
	}
	int_put_filled(box_x + border, box_y + box_h - border - fdy, box_w - 2 * border, initial_footer, COLOR_CHOICE_NORMAL);
	int_idle_time_reset();
	int_update(false);
	play_poll();

	scraper_wait_release_and_clear();

	DWORD start_time = GetTickCount();
	DWORD wait_ms = (DWORD)timeout_seconds * 1000;
	int last_s = timeout_seconds;

	while (true) {
		MSG win_msg;
		while (PeekMessageA(&win_msg, NULL, 0, 0, PM_REMOVE)) {
			TranslateMessage(&win_msg);
			DispatchMessageA(&win_msg);
		}
		play_poll();
		keyb_poll();
		joystickb_poll();
		Sleep(20);
		event_poll();

		if (timeout_seconds > 0) {
			DWORD elapsed = GetTickCount() - start_time;
			if (elapsed >= wait_ms) break;

			int remaining_s = (int)((wait_ms - elapsed + 999) / 1000);
			if (remaining_s < 1) remaining_s = 1;

			if (remaining_s != last_s) {
				last_s = remaining_s;
				string cur_footer = "Retornando ao menu em " + to_str(remaining_s) + "s... (ou pressione [VOLTAR])";
				int_put_filled(box_x + border, box_y + box_h - border - fdy, box_w - 2 * border, cur_footer, COLOR_CHOICE_NORMAL);
				int_update(false);
			}

			int k = event_pop();
			if (k == EVENT_ESC || k == EVENT_ESCEMULE || k == EVENT_ESC_FORCE) break;
			if (event_is_active(EVENT_ESCEMULE) || event_is_active(EVENT_ESC) || ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)) break;
		} else {
			int k = event_pop();
			if (k != 0 && k != EVENT_NONE) break;
			if (event_is_active(EVENT_ESCEMULE) || event_is_active(EVENT_ESC) || ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)) break;
		}
	}
	scraper_wait_release_and_clear();

	int_restore(save);
	int_update(true);
}

static void draw_scraper_box(const string& emu_name, int sys_id, int current_idx, int total_games,
                             const string& rom_name, const string& title, const string& status_msg,
                             int dl_count, int skip_count, int nf_count, int pct, bool is_final = false,
                             const string& footer_override = "")
{
	int border = int_font_dx_get() / 2;
	int fdy = int_font_dy_get();
	int box_w = int_dx_get() * 80 / 100;
	if (box_w < 500 && int_dx_get() >= 500) box_w = 500;
	int box_h = fdy * 15 + border * 4;
	int box_x = (int_dx_get() - box_w) / 2;
	int box_y = (int_dy_get() - box_h) / 2;

	int_box(box_x, box_y, box_w, box_h, 2, COLOR_CHOICE_TITLE.foreground);
	int_clear(box_x + 2, box_y + 2, box_w - 4, box_h - 4, COLOR_CHOICE_NORMAL.background);

	// Título do modal
	int_put_filled(box_x + border, box_y + border, box_w - 2 * border, " SCRAPER - SCREEN" "SCRAPER.FR", COLOR_CHOICE_TITLE);

	// Informações do emulador
	string emu_line = "Emulador: " + emu_name + (sys_id > 0 ? ("  [Sistema ID: " + to_str(sys_id) + "]") : "");
	int_put(box_x + border, box_y + border + fdy * 2, box_w - 2 * border, emu_line, COLOR_CHOICE_NORMAL);

	// Jogo atual ou Sistema atual
	string game_line;
	if (is_final) {
		game_line = "Status Geral: Processamento Finalizado";
	} else if (rom_name == "[SISTEMA]") {
		game_line = "Sistema: [" + to_str(current_idx + 1) + "/" + to_str(total_games) + "] " + emu_name;
	} else {
		game_line = "Jogo: [" + to_str(current_idx + 1) + "/" + to_str(total_games) + "] " + rom_name;
	}
	int_put(box_x + border, box_y + border + fdy * 4, box_w - 2 * border, game_line, COLOR_CHOICE_SELECT);

	if (!title.empty()) {
		string title_line = (rom_name == "[SISTEMA]") ? ("Midia: " + title) : ("Titulo: " + title);
		int_put(box_x + border, box_y + border + fdy * 5, box_w - 2 * border, title_line, COLOR_CHOICE_NORMAL);
	}

	// Linha de status
	string st_line = "Status: " + status_msg;
	int_put(box_x + border, box_y + border + fdy * 7, box_w - 2 * border, st_line, COLOR_CHOICE_NORMAL);

	// Barra de progresso visual
	int bar_width = 30;
	int filled = (pct * bar_width) / 100;
	string pbar = "[";
	for (int b = 0; b < bar_width; ++b) {
		if (b < filled) pbar += "=";
		else if (b == filled) pbar += ">";
		else pbar += " ";
	}
	pbar += "] " + to_str(pct) + "%";
	int_put(box_x + border, box_y + border + fdy * 9, box_w - 2 * border, pbar, COLOR_CHOICE_TITLE);

	// Estatísticas
	string stats = "Baixados: " + to_str(dl_count) + "  |  Ja existentes: " + to_str(skip_count) + "  |  Nao encontrados: " + to_str(nf_count);
	int_put(box_x + border, box_y + border + fdy * 11, box_w - 2 * border, stats, COLOR_CHOICE_NORMAL);

	// Instrução de cancelamento ou retorno
	if (!footer_override.empty()) {
		int_put(box_x + border, box_y + box_h - border - fdy, box_w - 2 * border, footer_override, COLOR_CHOICE_TITLE);
	} else if (is_final) {
		int_put(box_x + border, box_y + box_h - border - fdy, box_w - 2 * border, "Pressione [VOLTAR] para retornar ao menu...", COLOR_CHOICE_TITLE);
	} else {
		int_put(box_x + border, box_y + box_h - border - fdy, box_w - 2 * border, "Pressione [VOLTAR] a qualquer momento para cancelar", COLOR_CHOICE_NORMAL);
	}

	int_idle_time_reset();
	int_update(false);
	play_poll();
}

// =============================================================================
// Download de Artes do Sistema / Plataforma (ScreenScraper)
// =============================================================================

static DWORD get_file_size(const string& path)
{
	HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (h == INVALID_HANDLE_VALUE) return 0;
	DWORD sz = GetFileSize(h, NULL);
	CloseHandle(h);
	return sz;
}

static bool download_system_media_item(HINTERNET& hInternet, int system_id,
                                       const string& ss_user, const string& ss_pass,
                                       const string& devid, const string& devpass,
                                       bool is_video, const vector<string>& candidates,
                                       const string& dest_file, bool& canceled)
{
	if (dest_file.empty()) return false;
	if (os_file_exists(dest_file)) return true;

	ensure_dir_exists(get_dir(dest_file));

	string endpoint = is_video ? "https://api.screenscraper.fr/api2/mediaVideoSysteme.php"
	                           : "https://api.screenscraper.fr/api2/mediaSysteme.php";

	string base_url = endpoint + "?devid=" + url_encode(devid)
	                + "&devpassword=" + url_encode(devpass)
	                + "&softname=" + string(SCRAPER_SOFT)
	                + "&ssid=" + url_encode(ss_user)
	                + "&sspassword=" + url_encode(ss_pass)
	                + "&systemeid=" + to_str(system_id)
	                + "&media=";

	string temp_file = dest_file + ".tmp";

	for (size_t i = 0; i < candidates.size(); ++i) {
		if (canceled || scraper_check_cancel()) {
			canceled = true;
			remove(temp_file.c_str());
			return false;
		}

		string url = base_url + url_encode(candidates[i]);
		if (http_download_file(hInternet, url, temp_file, canceled)) {
			DWORD sz = get_file_size(temp_file);
			if (sz > 100) {
				remove(dest_file.c_str());
				MoveFileA(temp_file.c_str(), dest_file.c_str());
				return true;
			} else {
				remove(temp_file.c_str());
			}
		}
		if (canceled) {
			remove(temp_file.c_str());
			return false;
		}
	}

	remove(temp_file.c_str());
	return false;
}

static bool is_media_file_path(const string& p)
{
	size_t dot = p.rfind('.');
	if (dot == string::npos) return false;
	size_t slash = p.find_last_of("\\/");
	if (slash != string::npos && dot < slash) return false;

	string ext = to_lower(p.substr(dot));
	return (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" ||
	        ext == ".bmp" || ext == ".pcx" || ext == ".ico" || ext == ".mp4" ||
	        ext == ".mng" || ext == ".avi" || ext == ".flv" || ext == ".mkv");
}

static string resolve_system_media_dir(string p)
{
	p = trim(p);
	if (p.empty() || p == "none") return "";

	if (p.size() >= 2 && p[0] == '"' && p[p.size() - 1] == '"') {
		p = p.substr(1, p.size() - 2);
		p = trim(p);
	}
	if (p.empty() || p == "none") return "";

	// Se apontar para um arquivo de mídia (ex: ".\Artes\menu\background\menu.png"), extrai o diretório
	if (is_media_file_path(p)) {
		p = get_dir(p);
	}

	// Normaliza separadores de pasta para o formato Windows '\'
	for (size_t i = 0; i < p.size(); ++i) {
		if (p[i] == '/') p[i] = '\\';
	}

	// Remove barra invertida final excedente se não for raiz ("C:\")
	while (p.size() > 1 && p[p.size() - 1] == '\\' && !(p.size() == 3 && p[1] == ':')) {
		p.erase(p.size() - 1);
	}

	return p;
}

static void split_system_paths(const string& raw, vector<string>& out)
{
	out.clear();
	if (raw.empty() || raw == "none") return;
	string cur;
	for (size_t i = 0; i < raw.size(); ++i) {
		char c = raw[i];
		if (c == ';' || (c == ':' && !(i == 1 && isalpha((unsigned char)raw[0])))) {
			string trimmed = trim(cur);
			if (!trimmed.empty() && trimmed != "none") {
				out.push_back(trimmed);
			}
			cur.clear();
		} else {
			cur += c;
		}
	}
	string trimmed = trim(cur);
	if (!trimmed.empty() && trimmed != "none") {
		out.push_back(trimmed);
	}
}

static string get_rc_system_path_raw(const config_state& rs, const string& tag)
{
	// 1. Tenta ler diretamente do advmenu.rc
	string val = read_tag_from_rc(tag);
	if (!val.empty()) {
		return val;
	}

	// 2. Fallback para os campos já carregados em rs.menu_systems
	if (rs.menu_systems) {
		if (tag == "menu_systems_marquees")   return rs.menu_systems->user_marquee_path_get();
		if (tag == "menu_systems_titles")     return rs.menu_systems->user_title_path_get();
		if (tag == "menu_systems_altss")      return rs.menu_systems->user_alts_path_get();
		if (tag == "menu_systems_flyers")     return rs.menu_systems->user_flyer_path_get();
		if (tag == "menu_systems_cabinets")   return rs.menu_systems->user_cabinet_path_get();
		if (tag == "menu_systems_icons")      return rs.menu_systems->user_icon_path_get();
		if (tag == "menu_systems_background") return rs.menu_systems->nocustom_background_path_get();
		if (tag == "menu_systems_start")      return rs.menu_systems->nocustom_start_path_get();
	}

	return "";
}

struct SystemArtItem {
	string label;
	string dir;
	string filename;
	bool is_video;
	vector<string> candidates;
};

static void add_system_art_item(vector<SystemArtItem>& items,
                                const string& label, const string& dir,
                                const string& filename, bool is_video,
                                const vector<string>& candidates)
{
	if (dir.empty() || dir == "none") return;

	string target_dest = path_join(dir, filename);
	for (size_t k = 0; k < items.size(); ++k) {
		if (path_join(items[k].dir, items[k].filename) == target_dest) {
			return; // Evita duplicata se duas tags apontarem para a mesma pasta e arquivo
		}
	}

	SystemArtItem it;
	it.label = label;
	it.dir = dir;
	it.filename = filename;
	it.is_video = is_video;
	it.candidates = candidates;
	items.push_back(it);
}

static void scrape_system_media(config_state& rs, HINTERNET& hInternet,
                                const string& selected_emu, const string& disp_emu, int system_id,
                                const string& ss_user, const string& ss_pass,
                                int current_sys_idx, int total_systems,
                                int& downloaded_count, int& skipped_count, int& not_found_count,
                                bool& canceled)
{
	if (system_id <= 0 || canceled) return;

	// Lê e respeita estritamente o que estiver configurado no advmenu.rc
	string raw_marquees   = get_rc_system_path_raw(rs, "menu_systems_marquees");
	string raw_background = get_rc_system_path_raw(rs, "menu_systems_background");
	string raw_titles     = get_rc_system_path_raw(rs, "menu_systems_titles");
	string raw_altss      = get_rc_system_path_raw(rs, "menu_systems_altss");
	string raw_flyers     = get_rc_system_path_raw(rs, "menu_systems_flyers");
	string raw_cabinets   = get_rc_system_path_raw(rs, "menu_systems_cabinets");
	string raw_icons      = get_rc_system_path_raw(rs, "menu_systems_icons");
	string raw_start      = get_rc_system_path_raw(rs, "menu_systems_start");

	// Fallback padrão se não especificado no RC nem no menu_systems (e não for "none")
	if (raw_marquees.empty())   raw_marquees   = rs.system_marquees_folder.empty() ? ".\\Artes\\menu\\marquees" : rs.system_marquees_folder;
	if (raw_background.empty()) raw_background = ".\\Artes\\menu\\background\\menu.png";
	if (raw_titles.empty())     raw_titles     = rs.system_backgrounds_folder.empty() ? ".\\Artes\\menu\\titles" : rs.system_backgrounds_folder;
	if (raw_altss.empty())      raw_altss      = ".\\Artes\\menu\\altss";
	if (raw_flyers.empty())     raw_flyers     = ".\\Artes\\menu\\flyers";
	if (raw_cabinets.empty())   raw_cabinets   = ".\\Artes\\menu\\cabinets";
	if (raw_icons.empty())      raw_icons      = ".\\Artes\\menu\\icons";
	if (raw_start.empty())      raw_start      = ".\\Artes\\menu\\start";

	string dir_sys_marquees   = resolve_system_media_dir(raw_marquees);
	string dir_sys_background = resolve_system_media_dir(raw_background);
	string dir_sys_titles     = resolve_system_media_dir(raw_titles);
	string dir_sys_flyers     = resolve_system_media_dir(raw_flyers);
	string dir_sys_cabinets   = resolve_system_media_dir(raw_cabinets);
	string dir_sys_icons      = resolve_system_media_dir(raw_icons);
	string dir_sys_start      = resolve_system_media_dir(raw_start);

	string dir_sys_altss_video = "";
	string dir_sys_altss_snap  = "";
	if (raw_altss != "none" && !raw_altss.empty()) {
		vector<string> spl_altss;
		split_system_paths(raw_altss, spl_altss);
		for (size_t i = 0; i < spl_altss.size(); ++i) {
			string p_upper = to_upper(spl_altss[i]);
			if (p_upper.find("VIDEO") != string::npos || p_upper.find("CLIP") != string::npos || p_upper.find("MOVIE") != string::npos) {
				if (dir_sys_altss_video.empty()) dir_sys_altss_video = resolve_system_media_dir(spl_altss[i]);
			} else if (p_upper.find("SCREENSHOT") != string::npos || p_upper.find("SNAP") != string::npos || p_upper.find("PHOTO") != string::npos) {
				if (dir_sys_altss_snap.empty()) dir_sys_altss_snap = resolve_system_media_dir(spl_altss[i]);
			}
		}
		for (size_t i = 0; i < spl_altss.size(); ++i) {
			if (dir_sys_altss_snap.empty()) {
				dir_sys_altss_snap = resolve_system_media_dir(spl_altss[i]);
			} else if (dir_sys_altss_video.empty()) {
				dir_sys_altss_video = resolve_system_media_dir(spl_altss[i]);
			}
		}
		if (dir_sys_altss_video.empty() && !dir_sys_altss_snap.empty()) {
			dir_sys_altss_video = dir_sys_altss_snap;
		}
	}

	vector<SystemArtItem> items;

	// 1. Marquee do Sistema (menu_systems_marquees - Wheel / Logo)
	{
		vector<string> cand;
		cand.push_back("wheel(wor)");
		cand.push_back("wheel(us)");
		cand.push_back("wheel");
		add_system_art_item(items, "Marquee", dir_sys_marquees, selected_emu + ".png", false, cand);
	}

	// 2. Background do Sistema (menu_systems_background - Wallpaper / Fundo)
	{
		vector<string> cand;
		cand.push_back("background(wor)");
		cand.push_back("illustration(wor)");
		add_system_art_item(items, "Background", dir_sys_background, selected_emu + ".png", false, cand);
	}

	// 3. Title do Sistema (menu_systems_titles - Tela de Título / Wallpaper)
	{
		vector<string> cand;
		cand.push_back("screenmarquee(wor)");
		cand.push_back("background(wor)");
		add_system_art_item(items, "Title", dir_sys_titles, selected_emu + ".png", false, cand);
	}

	// 4. Vídeo do Sistema (menu_systems_altss - Vídeo de Apresentação)
	if (!dir_sys_altss_video.empty()) {
		vector<string> cand;
		cand.push_back("video");
		add_system_art_item(items, "Video", dir_sys_altss_video, selected_emu + ".mp4", true, cand);
	}

	// 5. Snap do Sistema (menu_systems_altss - Screenshot / Foto)
	{
		vector<string> cand;
		cand.push_back("photo(wor)");
		cand.push_back("illustration(wor)");
		add_system_art_item(items, "Snap", dir_sys_altss_snap, selected_emu + ".png", false, cand);
	}

	// 6. Start / Intro do Sistema (menu_systems_start - Vídeo de Abertura do Sistema)
	{
		vector<string> cand;
		cand.push_back("introvideo");
		cand.push_back("video");
		add_system_art_item(items, "Start", dir_sys_start, selected_emu + ".mp4", true, cand);
	}

	// 7. Flyer do Sistema (menu_systems_flyers - Box / Capa / Ilustração)
	{
		vector<string> cand;
		cand.push_back("illustration(wor)");
		cand.push_back("box3D(wor)");
		add_system_art_item(items, "Flyer", dir_sys_flyers, selected_emu + ".png", false, cand);
	}

	// 8. Cabinet / Console do Sistema (menu_systems_cabinets - Console 3D / Gabinete)
	{
		vector<string> cand;
		cand.push_back("photo(wor)");
		cand.push_back("BoitierConsole3D(wor)");
		add_system_art_item(items, "Cabinet", dir_sys_cabinets, selected_emu + ".png", false, cand);
	}

	// 9. Ícone do Sistema (menu_systems_icons - Ícone do Sistema)
	{
		vector<string> cand;
		cand.push_back("icon");
		cand.push_back("minicon");
		add_system_art_item(items, "Icon", dir_sys_icons, selected_emu + ".png", false, cand);
	}

	int total_items_all = total_systems * (int)items.size();
	if (total_items_all <= 0) total_items_all = 1;

	for (size_t i = 0; i < items.size(); ++i) {
		if (canceled || scraper_check_cancel()) {
			canceled = true;
			break;
		}

		int current_item_idx = current_sys_idx * (int)items.size() + (int)i;
		int pct = (current_item_idx * 100) / total_items_all;
		if (pct > 100) pct = 100;

		string dest = path_join(items[i].dir, items[i].filename);

		// Verificar se o arquivo já existe no destino
		bool already_exists = os_file_exists(dest);
		if (!already_exists && disp_emu != selected_emu) {
			string alt_dest = path_join(items[i].dir, disp_emu + (items[i].is_video ? ".mp4" : ".png"));
			if (os_file_exists(alt_dest)) already_exists = true;
		}
		if (!already_exists && !items[i].is_video) {
			if (file_exists_media(items[i].dir, selected_emu, "png", "jpg", "jpeg", "pcx")) already_exists = true;
			if (disp_emu != selected_emu && file_exists_media(items[i].dir, disp_emu, "png", "jpg", "jpeg", "pcx")) already_exists = true;
		} else if (!already_exists && items[i].is_video) {
			if (file_exists_media(items[i].dir, selected_emu, "mp4", "mng", "avi", "flv", "mkv")) already_exists = true;
			if (disp_emu != selected_emu && file_exists_media(items[i].dir, disp_emu, "mp4", "mng", "avi", "flv", "mkv")) already_exists = true;
		}

		if (already_exists) {
			skipped_count++;
			draw_scraper_box(disp_emu, system_id, current_sys_idx, total_systems,
			                 "[SISTEMA]", items[i].label, items[i].label + " ja existe localmente.",
			                 downloaded_count, skipped_count, not_found_count, pct);
			continue;
		}

		draw_scraper_box(disp_emu, system_id, current_sys_idx, total_systems,
		                 "[SISTEMA]", items[i].label, "Baixando " + items[i].label + " do sistema...",
		                 downloaded_count, skipped_count, not_found_count, pct);

		// Obter credenciais de desenvolvedor embutidas no código
		string devid, devpass;
		scraper_dev_credentials_get(devid, devpass);

		if (download_system_media_item(hInternet, system_id, ss_user, ss_pass,
		                               devid, devpass,
		                               items[i].is_video, items[i].candidates, dest, canceled)) {
			downloaded_count++;
			draw_scraper_box(disp_emu, system_id, current_sys_idx, total_systems,
			                 "[SISTEMA]", items[i].label, items[i].label + " baixado com sucesso!",
			                 downloaded_count, skipped_count, not_found_count, pct);
		} else {
			if (!canceled) {
				not_found_count++;
				draw_scraper_box(disp_emu, system_id, current_sys_idx, total_systems,
				                 "[SISTEMA]", items[i].label, items[i].label + " nao disponivel no ScreenScraper.",
				                 downloaded_count, skipped_count, not_found_count, pct);
			}
		}
		if (canceled) break;
	}
}

// =============================================================================
// Fluxo Principal do Scraper
// =============================================================================

int run_scraper(config_state& rs)
{
	scraper_running_scope scope;

	// 0. Inicializar ambiente do Scraper na raiz do advmenu (Scraper\screenscraper.fr)
	init_scraper_environment();
	string sdir = get_scraper_dir();

	// 1. Ler credenciais
	string ss_user, ss_pass;
	if (!scraper_credentials_get(rs, ss_user, ss_pass)) {
		draw_modal_message("SCRAPER - CREDENCIAIS NAO ENCONTRADAS",
		                   "Nenhuma credencial configurada no momento.",
		                   "Abrindo tela para adicionar credenciais...",
		                   2);
		if (run_scraper_credentials_dialog(rs)) {
			if (!scraper_credentials_get(rs, ss_user, ss_pass)) {
				return 0;
			}
		} else {
			return 0;
		}
	}

	// 1.1. Credenciais de desenvolvedor embutidas no código (nunca lidas do .rc)
	string devid, devpass;
	scraper_dev_credentials_get(devid, devpass);

	// 2. Inicializar WinINet
	scraper_wait_release_and_clear();
	event_clear();

	HINTERNET hInternet = InternetOpenA(SCRAPER_SOFT, INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
	if (!hInternet) {
		draw_modal_message("SCRAPER - ERRO DE REDE",
		                   "Nao foi possivel inicializar o servico de rede do Windows (WinINet).", "");
		return 0;
	}
	DWORD timeout_ms = 10000;
	InternetSetOptionA(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout_ms, sizeof(timeout_ms));
	InternetSetOptionA(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout_ms, sizeof(timeout_ms));
	InternetSetOptionA(hInternet, INTERNET_OPTION_SEND_TIMEOUT, &timeout_ms, sizeof(timeout_ms));

	// 3. Testar credenciais no ScreenScraper
	string auth_url = "https://api.screenscraper.fr/api2/ssuserInfos.php?devid=" + url_encode(devid)
	                + "&devpassword=" + url_encode(devpass)
	                + "&softname=" + string(SCRAPER_SOFT)
	                + "&output=json&ssid=" + url_encode(ss_user)
	                + "&sspassword=" + url_encode(ss_pass);

	string auth_resp;
	bool auth_canceled = false;
	if (!http_get_string(hInternet, auth_url, auth_resp, auth_canceled) || !is_auth_successful(auth_resp)) {
		if (auth_canceled) {
			if (hInternet) { InternetCloseHandle(hInternet); hInternet = NULL; }
			scraper_wait_release_and_clear();
			return 0;
		}
		string err = "Nao foi possivel conectar ou autenticar no screenscraper.fr.";
		string sub = "Verifique sua conexao com a internet ou firewall.";
		if (auth_resp.find("Erreur de login") != string::npos || auth_resp.find("refuse") != string::npos) {
			err = "Usuario ou senha incorretos no advmenu.rc!";
			sub = "Verifique o usuario e senha no advmenu.rc.";
		} else if (auth_resp.find("quotarefu") != string::npos || auth_resp.find("cota") != string::npos) {
			err = "Cota diaria de requisicoes atingida no ScreenScraper!";
			sub = "Aguarde ate amanha para novas requisicoes.";
		} else if (auth_resp.empty()) {
			err = "Tempo limite esgotado ou sem conexao com o servidor.";
		}
		if (hInternet) { InternetCloseHandle(hInternet); hInternet = NULL; }
		draw_modal_message("SCRAPER - FALHA NA AUTENTICACAO", err, sub, 5);
		return 0;
	}

	// 4. Exibir lista de emuladores instalados (com suporte a emulator_name_exibition no advmenu.rc)
	choice_bag ch;
	ch.insert(ch.end(), choice("TODOS OS SISTEMAS (MENU)", -1));
	for (size_t k = 0; k < ListaEmuladores.size(); ++k) {
		string disp_name = get_emulator_display_name(ListaEmuladores[k]);
		ch.insert(ch.end(), choice(disp_name, (int)k));
	}
	if (ch.empty()) {
		if (hInternet) { InternetCloseHandle(hInternet); hInternet = NULL; }
		draw_modal_message("SCRAPER", "Nenhum emulador instalado foi encontrado.", "");
		return 0;
	}

	choice_bag::iterator ch_it = ch.begin();
	void* save_menu = int_save();
	int key = ch.run(" SCRAPER - ESCOLHA O EMULADOR", SECOND_CHOICE_X, SECOND_CHOICE_Y, SCRAPER_CHOICE_DX, ch_it);
	int_restore(save_menu);

	if (key != EVENT_ENTER) {
		if (hInternet) { InternetCloseHandle(hInternet); hInternet = NULL; }
		scraper_wait_release_and_clear();
		return 0;
	}

	if (ch_it->value_get() == -1) {
		int sys_dl = 0, sys_skip = 0, sys_nf = 0;
		bool sys_canc = false;
		size_t total_sys = ListaEmuladores.size();

		for (size_t s = 0; s < total_sys; ++s) {
			if (sys_canc || scraper_check_cancel()) { sys_canc = true; break; }
			string emu_item = ListaEmuladores[s];
			string disp_item = get_emulator_display_name(emu_item);
			int sys_id = scraper_system_id_get(emu_item);
			if (sys_id > 0) {
				scrape_system_media(rs, hInternet, emu_item, disp_item, sys_id, ss_user, ss_pass,
				                    (int)s, (int)total_sys, sys_dl, sys_skip, sys_nf, sys_canc);
			} else {
				int pct = (total_sys > 0) ? (int)((s * 100) / total_sys) : 0;
				draw_scraper_box(disp_item, 0, (int)s, (int)total_sys,
				                 "[SISTEMA]", "Geral", "Sistema sem correspondencia no ScreenScraper, pulando...",
				                 sys_dl, sys_skip, sys_nf, pct);
			}
		}

		if (rs.menu_systems) {
			rs.menu_systems->preview_set(rs.gar);
		}
		InternetCloseHandle(hInternet);

		if (sys_canc) {
			draw_modal_message("SCRAPER CANCELADO", "Operacao cancelada pelo usuario.", "", 2);
		} else {
			draw_scraper_box("TODOS OS SISTEMAS", 0, (int)total_sys, (int)total_sys,
			                 "[SISTEMA]", "", "Processamento de todos os sistemas concluido!",
			                 sys_dl, sys_skip, sys_nf, 100, true);
			scraper_wait_release_and_clear();
			DWORD start_time = GetTickCount();
			while (GetTickCount() - start_time < 5000) {
				MSG msg_win;
				while (PeekMessageA(&msg_win, NULL, 0, 0, PM_REMOVE)) {
					TranslateMessage(&msg_win);
					DispatchMessageA(&msg_win);
				}
				play_poll();
				keyb_poll();
				joystickb_poll();
				Sleep(40);
				event_poll();
				int k = event_pop();
				if (k != 0 && k != EVENT_NONE) break;
				if (event_is_active(EVENT_ESCEMULE) || event_is_active(EVENT_ESC) || ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)) break;
			}
			scraper_wait_release_and_clear();
		}
		return (sys_dl > 0) ? 1 : 0;
	}

	if (ch_it->value_get() < 0 || ch_it->value_get() >= (int)ListaEmuladores.size()) {
		if (hInternet) { InternetCloseHandle(hInternet); hInternet = NULL; }
		scraper_wait_release_and_clear();
		return 0;
	}

	string selected_emu = ListaEmuladores[ch_it->value_get()];
	string disp_emu = get_emulator_display_name(selected_emu);

	// Localizar o emulador em rs.emu
	emulator* target_emu = 0;
	for (pemulator_container::iterator it = rs.emu.begin(); it != rs.emu.end(); ++it) {
		if ((*it)->user_name_get() == selected_emu) {
			target_emu = *it;
			break;
		}
	}
	if (!target_emu) {
		InternetCloseHandle(hInternet);
		draw_modal_message("SCRAPER", "Emulador selecionado nao encontrado na configuracao.", "");
		return 0;
	}

	// 5. Resolver caminhos definidos no advmenu.rc relativos ao diretório do emulador (com suporte a CMD)
	string dir_screenshots, dir_videos;
	vector<string> altss_paths;
	string resolved_alts = resolve_emu_path(target_emu, target_emu->user_alts_path_get(), target_emu->config_alts_path_get());
	split_paths(resolved_alts, altss_paths);
	for (size_t i = 0; i < altss_paths.size(); ++i) {
		string p_upper = to_upper(altss_paths[i]);
		if (p_upper.find("VIDEO") != string::npos || p_upper.find("CLIP") != string::npos || p_upper.find("MOVIE") != string::npos) {
			if (dir_videos.empty()) dir_videos = altss_paths[i];
		} else if (p_upper.find("SCREENSHOT") != string::npos || p_upper.find("SNAP") != string::npos) {
			if (dir_screenshots.empty()) dir_screenshots = altss_paths[i];
		}
	}
	for (size_t i = 0; i < altss_paths.size(); ++i) {
		if (altss_paths[i] == dir_videos || altss_paths[i] == dir_screenshots) continue;
		if (dir_screenshots.empty()) {
			dir_screenshots = altss_paths[i];
		} else if (dir_videos.empty()) {
			dir_videos = altss_paths[i];
		}
	}

	string dir_flyers    = resolve_emu_path(target_emu, target_emu->user_flyer_path_get(), target_emu->config_flyer_path_get());
	string dir_cabinets  = resolve_emu_path(target_emu, target_emu->user_cabinet_path_get(), target_emu->config_cabinet_path_get());
	string dir_icons     = resolve_emu_path(target_emu, target_emu->user_icon_path_get(), target_emu->config_icon_path_get());
	string dir_marquees  = resolve_emu_path(target_emu, target_emu->user_marquee_path_get(), target_emu->config_marquee_path_get());
	string dir_titles    = resolve_emu_path(target_emu, target_emu->user_title_path_get(), target_emu->config_title_path_get());
	string dir_roms      = resolve_emu_path(target_emu, target_emu->user_rom_path_get(), target_emu->config_rom_path_get());

	if (dir_screenshots == "none") dir_screenshots = "";
	if (dir_videos == "none") dir_videos = "";
	if (dir_flyers == "none") dir_flyers = "";
	if (dir_cabinets == "none") dir_cabinets = "";
	if (dir_icons == "none") dir_icons = "";
	if (dir_marquees == "none") dir_marquees = "";
	if (dir_titles == "none") dir_titles = "";

	int system_id = scraper_system_id_get(selected_emu);

	// 5.1. Carregar mapeamento customizado de jogos do emulador (<EMULADOR>.txt)
	string emu_txt_file = sdir + "\\" + sanitize_filename(selected_emu) + ".txt";
	map<string, string> game_id_map;
	load_game_id_map(emu_txt_file, game_id_map);
	if (disp_emu != selected_emu) {
		string disp_txt_file = sdir + "\\" + sanitize_filename(disp_emu) + ".txt";
		load_game_id_map(disp_txt_file, game_id_map);
	}

	// 5.2. Carregar lista de tradução (.lst) configurada em xml_dir (ex: .\Listas\ARCADE.lst)
	string xml_dir = get_xml_dir(rs);
	string lst_file = path_join(xml_dir, selected_emu + ".lst");
	map<string, string> lst_map;
	vector<string> lst_order;
	bool lst_modified = false;
	load_lst_file(lst_file, lst_map, lst_order);

	// 6. Coletar jogos do emulador
	vector<ScraperGameEntry> games;
	for (game_set::const_iterator gi = rs.gar.begin(); gi != rs.gar.end(); ++gi) {
		if (gi->emulator_get() && gi->emulator_get()->user_name_get() == selected_emu) {
			if (is_bios_game(*gi))
				continue;

			ScraperGameEntry ge;
			ge.rom_name = gi->name_without_emulator_get();
			size_t slash = ge.rom_name.find_last_of("/\\");
			if (slash != string::npos) ge.rom_name = ge.rom_name.substr(slash + 1);

			if (is_bios_name(ge.rom_name))
				continue;

			if (!gi->rom_zip_set_get().empty()) {
				string rpath = gi->rom_zip_set_get().front();
				size_t rslash = rpath.find_last_of("/\\");
				ge.rom_file = (rslash != string::npos) ? rpath.substr(rslash + 1) : rpath;
			} else {
				ge.rom_file = ge.rom_name + ".zip";
			}

			ge.title = gi->description_tree_get();
			if (ge.title.empty()) ge.title = gi->description_get();
			if (ge.title.empty()) ge.title = ge.rom_name;
			if (is_bios_description(ge.title))
				continue;

			games.push_back(ge);
		}
	}

	// Fallback por varredura de diretório caso rs.gar esteja vazio para o emulador
	if (games.empty() && !dir_roms.empty()) {
		vector<string> rom_paths;
		split_paths(dir_roms, rom_paths);
		for (size_t rp = 0; rp < rom_paths.size(); ++rp) {
			string search_pat = rom_paths[rp];
			if (search_pat[search_pat.length() - 1] != '\\' && search_pat[search_pat.length() - 1] != '/')
				search_pat += "\\";
			string filter = target_emu->user_rom_filter_get();
			search_pat += (!filter.empty() && filter != "none") ? filter : "*.*";

			WIN32_FIND_DATAA fd;
			HANDLE hFind = FindFirstFileA(search_pat.c_str(), &fd);
			if (hFind != INVALID_HANDLE_VALUE) {
				do {
					if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
						string fn = fd.cFileName;
						size_t dot = fn.rfind('.');
						string base = (dot != string::npos) ? fn.substr(0, dot) : fn;
						if (is_bios_name(base))
							continue;
						ScraperGameEntry ge;
						ge.rom_name = base;
						ge.rom_file = fn;
						ge.title = base;
						games.push_back(ge);
					}
				} while (FindNextFileA(hFind, &fd));
				FindClose(hFind);
			}
		}
	}

	if (games.empty()) {
		// Mesmo sem jogos na pasta de ROMs, executa o scraper para as mídias do sistema
		int sys_dl = 0, sys_skip = 0, sys_nf = 0;
		bool sys_canc = false;
		scrape_system_media(rs, hInternet, selected_emu, disp_emu, system_id, ss_user, ss_pass,
		                    0, 1, sys_dl, sys_skip, sys_nf, sys_canc);
		if (rs.menu_systems) {
			rs.menu_systems->preview_set(rs.gar);
		}
		InternetCloseHandle(hInternet);
		if (sys_dl > 0) {
			draw_modal_message("SCRAPER", "Artes do sistema baixadas!", "Nenhum jogo encontrado para o emulador " + selected_emu + ".", 3);
		} else {
			draw_modal_message("SCRAPER", "Nenhum jogo encontrado para o emulador " + selected_emu + ".", "");
		}
		return 0;
	}

	// 7. Esmaecer a tela (efeito Fade/Darken)
	void* save_screen = int_save();
	adv_color_rgb dark = { 0, 0, 0, 0 };
	int_clear_alpha(0, 0, int_dx_get(), int_dy_get(), dark);
	int_clear_alpha(0, 0, int_dx_get(), int_dy_get(), dark);
	int_update(false);

	// 8. Loop de Scraping
	int downloaded_count = 0;
	int skipped_count = 0;
	int not_found_count = 0;
	bool canceled = false;
	size_t total_games = games.size();

	vector<string> regions_prio;
	regions_prio.push_back("wor");
	regions_prio.push_back("us");
	regions_prio.push_back("br");
	regions_prio.push_back("eu");
	regions_prio.push_back("");

	// 7.1. Baixar artes do sistema/plataforma se não existirem
	scrape_system_media(rs, hInternet, selected_emu, disp_emu, system_id, ss_user, ss_pass,
	                    0, 1, downloaded_count, skipped_count, not_found_count, canceled);

	for (size_t g = 0; g < total_games; ++g) {
		if (canceled) break;
		string rom_name = games[g].rom_name;
		string rom_file = games[g].rom_file;
		string title    = games[g].title;
		int pct = (int)((g * 100) / total_games);

		// Verificar comando voltar (ou ESC) para cancelar
		if (scraper_check_cancel()) {
			canceled = true;
			break;
		}

		string clean_rom = rom_name;
		size_t dot_pos = clean_rom.rfind('.');
		if (dot_pos != string::npos) {
			clean_rom = clean_rom.substr(0, dot_pos);
		}
		string key_lst = to_lower(clean_rom);

		// Se o jogo ja possui traducao no .lst, sincroniza o titulo exibido
		if (lst_map.find(key_lst) != lst_map.end()) {
			title = normalize_menu_string(lst_map[key_lst]);
			if (title != lst_map[key_lst]) {
				lst_map[key_lst] = title;
				lst_modified = true;
			}
			games[g].title = title;
		} else if (!title.empty() && title != rom_name) {
			title = clean_api_text(title);
			games[g].title = title;
			lst_order.push_back(key_lst);
			lst_map[key_lst] = title;
			lst_modified = true;
		}

		// Definir arquivos de destino e verificar se já existem
		string target_wheel, target_marquee, target_snap, target_video, target_flyer, target_cabinet, target_title;
		bool need_wheel = false, need_marquee = false, need_snap = false, need_video = false;
		bool need_flyer = false, need_cabinet = false, need_title = false;

		if (!dir_icons.empty()) {
			target_wheel = path_join(dir_icons, clean_rom + ".png");
			if (!file_exists_media(dir_icons, clean_rom, "png", "jpg", "jpeg", "gif")) need_wheel = true;
		}
		if (!dir_marquees.empty()) {
			target_marquee = path_join(dir_marquees, clean_rom + ".png");
			if (!file_exists_media(dir_marquees, clean_rom, "png", "jpg", "jpeg", "gif")) need_marquee = true;
		}
		if (!dir_screenshots.empty()) {
			target_snap = path_join(dir_screenshots, clean_rom + ".png");
			if (!file_exists_media(dir_screenshots, clean_rom, "png", "jpg", "jpeg", "mng", "pcx")) need_snap = true;
		}
		if (!dir_videos.empty()) {
			target_video = path_join(dir_videos, clean_rom + ".mp4");
			if (!file_exists_media(dir_videos, clean_rom, "mp4", "mng", "avi", "flv", "mkv")) need_video = true;
		}
		if (!dir_flyers.empty()) {
			target_flyer = path_join(dir_flyers, clean_rom + ".png");
			if (!file_exists_media(dir_flyers, clean_rom, "png", "jpg", "jpeg", "pcx")) need_flyer = true;
		}
		if (!dir_cabinets.empty()) {
			target_cabinet = path_join(dir_cabinets, clean_rom + ".png");
			if (!file_exists_media(dir_cabinets, clean_rom, "png", "jpg", "jpeg")) need_cabinet = true;
		}
		if (!dir_titles.empty()) {
			target_title = path_join(dir_titles, clean_rom + ".png");
			if (!file_exists_media(dir_titles, clean_rom, "png", "jpg", "jpeg")) need_title = true;
		}

		// Se já possui todas as artes configuradas, pula requisição de rede
		if (!need_wheel && !need_marquee && !need_snap && !need_video && !need_flyer && !need_cabinet && !need_title) {
			skipped_count++;
			draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
			                 "Artes ja existentes (pulando)", downloaded_count, skipped_count, not_found_count, pct);
			continue;
		}

		draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
		                 "Consultando ScreenScraper...", downloaded_count, skipped_count, not_found_count, pct);

		string game_json;
		bool found = false;
		string matched_gid;

		// 0. Consulta prévia pelo arquivo de texto customizado do emulador (<EMULADOR>.txt)
		string key_rom = to_upper(rom_name);
		string key_file = to_upper(rom_file);
		string key_title = to_upper(title);

		if (game_id_map.find(key_rom) != game_id_map.end()) {
			matched_gid = game_id_map[key_rom];
		} else if (game_id_map.find(key_file) != game_id_map.end()) {
			matched_gid = game_id_map[key_file];
		} else if (!key_title.empty() && game_id_map.find(key_title) != game_id_map.end()) {
			matched_gid = game_id_map[key_title];
		}

		if (!matched_gid.empty()) {
			string id_url = "https://api.screenscraper.fr/api2/jeuInfos.php?devid=" + url_encode(devid)
			              + "&devpassword=" + url_encode(devpass)
			              + "&softname=" + string(SCRAPER_SOFT)
			              + "&output=json&ssid=" + url_encode(ss_user)
			              + "&sspassword=" + url_encode(ss_pass)
			              + "&gameid=" + matched_gid;
			if (http_get_string(hInternet, id_url, game_json, canceled) && is_success_response(game_json)) {
				found = true;
			}
			if (canceled) break;
		}

		// 1. Consulta por romnom com extensão do arquivo (ex: mslug.zip ou rom.sfc)
		if (!found && !canceled) {
			string query_url = "https://api.screenscraper.fr/api2/jeuInfos.php?devid=" + url_encode(devid)
			                 + "&devpassword=" + url_encode(devpass)
			                 + "&softname=" + string(SCRAPER_SOFT)
			                 + "&output=json&ssid=" + url_encode(ss_user)
			                 + "&sspassword=" + url_encode(ss_pass)
			                 + "&systemeid=" + to_str(system_id)
			                 + "&romtype=rom&romnom=" + url_encode(rom_file);

			if (http_get_string(hInternet, query_url, game_json, canceled) && is_success_response(game_json)) {
				found = true;
			}
			if (canceled) break;
		}

		// 2. Consulta por romnom com o nome base (sem extensão)
		if (!found && !canceled && rom_file != rom_name) {
			string query_url2 = "https://api.screenscraper.fr/api2/jeuInfos.php?devid=" + url_encode(devid)
			                  + "&devpassword=" + url_encode(devpass)
			                  + "&softname=" + string(SCRAPER_SOFT)
			                  + "&output=json&ssid=" + url_encode(ss_user)
			                  + "&sspassword=" + url_encode(ss_pass)
			                  + "&systemeid=" + to_str(system_id)
			                  + "&romtype=rom&romnom=" + url_encode(rom_name);
			if (http_get_string(hInternet, query_url2, game_json, canceled) && is_success_response(game_json)) {
				found = true;
			}
			if (canceled) break;
		}

		// 3. Fallback para Arcade (systemeid=75) se o emulador for Capcom ou NeoGeo
		if (!found && !canceled && system_id != 75 && (system_id == 6 || system_id == 7 || system_id == 8 || system_id == 142)) {
			string query_url3 = "https://api.screenscraper.fr/api2/jeuInfos.php?devid=" + url_encode(devid)
			                  + "&devpassword=" + url_encode(devpass)
			                  + "&softname=" + string(SCRAPER_SOFT)
			                  + "&output=json&ssid=" + url_encode(ss_user)
			                  + "&sspassword=" + url_encode(ss_pass)
			                  + "&systemeid=75&romtype=rom&romnom=" + url_encode(rom_file);
			if (http_get_string(hInternet, query_url3, game_json, canceled) && is_success_response(game_json)) {
				found = true;
			}
			if (canceled) break;
		}

		// 4. Fallback: busca por nome/título via jeuRecherche.php
		if (!found && !canceled && !title.empty()) {
			string search_url = "https://api.screenscraper.fr/api2/jeuRecherche.php?devid=" + url_encode(devid)
			                  + "&devpassword=" + url_encode(devpass)
			                  + "&softname=" + string(SCRAPER_SOFT)
			                  + "&output=json&ssid=" + url_encode(ss_user)
			                  + "&sspassword=" + url_encode(ss_pass)
			                  + "&systemeid=" + to_str(system_id)
			                  + "&recherche=" + url_encode(title);
			string search_json;
			if (http_get_string(hInternet, search_url, search_json, canceled)) {
				size_t jeux_pos = search_json.find("\"jeux\"");
				if (jeux_pos != string::npos) {
					size_t id_key = search_json.find("\"id\"", jeux_pos);
					if (id_key != string::npos) {
						size_t colon = search_json.find(':', id_key);
						if (colon != string::npos) {
							size_t vstart = search_json.find('"', colon);
							if (vstart != string::npos) {
								size_t vend = search_json.find('"', vstart + 1);
								if (vend != string::npos) {
									string gid = search_json.substr(vstart + 1, vend - vstart - 1);
									string id_url = "https://api.screenscraper.fr/api2/jeuInfos.php?devid=" + url_encode(devid)
									              + "&devpassword=" + url_encode(devpass)
									              + "&softname=" + string(SCRAPER_SOFT)
									              + "&output=json&ssid=" + url_encode(ss_user)
									              + "&sspassword=" + url_encode(ss_pass)
									              + "&gameid=" + gid;
									if (http_get_string(hInternet, id_url, game_json, canceled) && is_success_response(game_json)) {
										found = true;
									}
								}
							}
						}
					}
				}
			}
			if (canceled) break;
		}

		if (canceled) break;

		if (!found) {
			not_found_count++;
			draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
			                 "Nao encontrado no ScreenScraper", downloaded_count, skipped_count, not_found_count, pct);
			Sleep(40);
			continue;
		}

		// Gravar associação do jogo no arquivo de texto do emulador para persistência e edição futura
		string discovered_id = parse_game_id(game_json);
		if (!discovered_id.empty()) {
			append_game_id_map(emu_txt_file, rom_name, discovered_id, game_id_map);
			if (!title.empty() && title != rom_name) {
				append_game_id_map(emu_txt_file, title, discovered_id, game_id_map);
			}
			if (disp_emu != selected_emu) {
				string disp_txt_file = sdir + "\\" + sanitize_filename(disp_emu) + ".txt";
				append_game_id_map(disp_txt_file, rom_name, discovered_id, game_id_map);
				if (!title.empty() && title != rom_name) {
					append_game_id_map(disp_txt_file, title, discovered_id, game_id_map);
				}
			}
		}

		// Extrair titulo oficial retornado pela API para o arquivo .lst de traducao
		string api_title = parse_game_title(game_json, regions_prio);
		if (!api_title.empty()) {
			title = api_title;
			games[g].title = api_title;

			// Atualiza no mapa da lista .lst
			if (lst_map.find(key_lst) == lst_map.end()) {
				lst_order.push_back(key_lst);
				lst_modified = true;
			} else if (lst_map[key_lst] != api_title) {
				lst_modified = true;
			}
			lst_map[key_lst] = api_title;

			// Salvar no arquivo .lst para persistencia imediata
			save_lst_file(lst_file, lst_map, lst_order);

			// Atualizar em tempo real a descricao do jogo na memoria (rs.gar)
			for (game_set::iterator gi = rs.gar.begin(); gi != rs.gar.end(); ++gi) {
				if (gi->emulator_get() && gi->emulator_get()->user_name_get() == selected_emu) {
					string gn = gi->name_without_emulator_get();
					size_t sl = gn.find_last_of("/\\");
					if (sl != string::npos) gn = gn.substr(sl + 1);
					size_t dt = gn.rfind('.');
					if (dt != string::npos) gn = gn.substr(0, dt);
					if (to_lower(gn) == key_lst) {
						gi->auto_description_set(api_title);
						break;
					}
				}
			}
		}

		// Extrair mídias da resposta
		vector<ScraperMedia> medias;
		parse_medias(game_json, medias);

		// Download: Wheel / Icon
		if (need_wheel && !file_exists_media(dir_icons, clean_rom, "png", "jpg", "jpeg", "gif")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("wheel-hd");
			types.push_back("wheel");
			types.push_back("wheel-carbon");
			types.push_back("wheel-steel");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Wheel...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_wheel, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Download: Marquee
		if (need_marquee && !file_exists_media(dir_marquees, clean_rom, "png", "jpg", "jpeg", "gif")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("marquee");
			types.push_back("screenmarquee");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Marquee...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_marquee, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Download: Screenshot
		if (need_snap && !file_exists_media(dir_screenshots, clean_rom, "png", "jpg", "jpeg", "mng", "pcx")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("ss");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Screenshot...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_snap, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Download: Video
		if (need_video && !file_exists_media(dir_videos, clean_rom, "mp4", "mng", "avi", "flv", "mkv")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("video-normalized");
			types.push_back("video");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Video...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_video, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Download: Flyer
		if (need_flyer && !file_exists_media(dir_flyers, clean_rom, "png", "jpg", "jpeg", "pcx")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("flyer");
			types.push_back("box-2D");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Flyer...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_flyer, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Download: Cabinet
		if (need_cabinet && !file_exists_media(dir_cabinets, clean_rom, "png", "jpg", "jpeg")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("box-2D");
			types.push_back("box-3D");
			types.push_back("box-2D-front");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Cabinet...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_cabinet, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Download: Title
		if (need_title && !file_exists_media(dir_titles, clean_rom, "png", "jpg", "jpeg")) {
			if (scraper_check_cancel()) { canceled = true; break; }
			vector<string> types;
			types.push_back("sstitle");
			string url = select_media_url(medias, types, regions_prio);
			if (!url.empty()) {
				draw_scraper_box(disp_emu, system_id, g, total_games, rom_name, title,
				                 "Baixando Title...", downloaded_count, skipped_count, not_found_count, pct);
				if (http_download_file(hInternet, url, target_title, canceled)) downloaded_count++;
				if (canceled) break;
			}
		}

		// Pausa responsiva verificando cancelamento
		for (int s = 0; s < 6; ++s) {
			if (scraper_check_cancel()) {
				canceled = true;
				break;
			}
			Sleep(5);
		}
		if (canceled) break;
	}

	if (hInternet) {
		InternetCloseHandle(hInternet);
		hInternet = NULL;
	}

	// Salvar lista de traducao .lst se houver novas traducoes
	if (lst_modified) {
		save_lst_file(lst_file, lst_map, lst_order);
	}

	// 9. Atualizar previews e midias no frontend
	if (downloaded_count > 0) {
		for (game_set::iterator it = rs.gar.begin(); it != rs.gar.end(); ++it) {
			if (it->emulator_get() == target_emu) {
				it->preview_snap_set(resource());
				it->preview_clip_set(resource());
				it->preview_flyer_set(resource());
				it->preview_cabinet_set(resource());
				it->preview_sound_set(resource());
				it->preview_icon_set(resource());
				it->preview_marquee_set(resource());
				it->preview_title_set(resource());
			}
		}
		target_emu->preview_set(rs.gar);
		if (rs.menu_systems) {
			rs.menu_systems->preview_set(rs.gar);
		}
		rs.restore_save();
		theme_reload_pending = true;
		LoopCheck = false;
	} else {
		target_emu->preview_set(rs.gar);
	}

	// 10. Tela de Resumo Final
	if (canceled) {
		draw_scraper_box(disp_emu, system_id, (int)total_games - 1, (int)total_games,
		                 "", "", "SCRAPER CANCELADO PELO USUARIO", downloaded_count, skipped_count, not_found_count, 100, true, "Pressione [VOLTAR] para retornar ao menu...");

		// Aguardar liberacao do comando voltar/ESC que acionou o cancelamento durante o download
		scraper_wait_release_and_clear();

		// Aguardar o usuario pressionar voltar (ou qualquer tecla) para fechar o resumo
		while (true) {
			MSG msg;
			while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
				TranslateMessage(&msg);
				DispatchMessageA(&msg);
			}
			play_poll();
			keyb_poll();
			joystickb_poll();
			Sleep(20);
			event_poll();
			int k = event_pop();
			if (k != 0 && k != EVENT_NONE) break;
			if (event_is_active(EVENT_ESCEMULE) || event_is_active(EVENT_ESC) || ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)) break;
		}

		// Aguardar liberacao do botao/tecla pressionado para nao repassar ao menu pai
		scraper_wait_release_and_clear();

		int_restore(save_screen);
		int_update(true);
		return (downloaded_count > 0) ? 1 : 0;
	} else if (downloaded_count > 0) {
		// Scraper concluído com novas mídias baixadas: exibir resumo por 5 segundos e recarregar diretamente sem reiniciar
		scraper_wait_release_and_clear();

		DWORD start_time = GetTickCount();
		DWORD wait_ms = 5000;

		while (true) {
			DWORD elapsed = GetTickCount() - start_time;
			if (elapsed >= wait_ms) break;

			int remaining_s = (int)((wait_ms - elapsed + 999) / 1000);
			if (remaining_s < 1) remaining_s = 1;

			string msg = "Recarregando em " + to_str(remaining_s) + "s... (ou pressione [VOLTAR])";
			draw_scraper_box(disp_emu, system_id, (int)total_games - 1, (int)total_games,
			                 "", "", "DOWNLOAD CONCLUIDO COM SUCESSO!", downloaded_count, skipped_count, not_found_count, 100, true, msg);

			MSG msg_win;
			while (PeekMessageA(&msg_win, NULL, 0, 0, PM_REMOVE)) {
				TranslateMessage(&msg_win);
				DispatchMessageA(&msg_win);
			}
			play_poll();
			keyb_poll();
			joystickb_poll();
			Sleep(40);
			event_poll();

			// Descarta entradas residuais do acionamento inicial nos primeiros 1.5s
			if (elapsed < 1500) {
				event_clear();
			} else {
				int k = event_pop();
				if (k == EVENT_ESC || k == EVENT_ESCEMULE || k == EVENT_ESC_FORCE ||
				    k == EVENT_ENTER || k == EVENT_SPACE ||
				    event_is_active(EVENT_ESCEMULE) || event_is_active(EVENT_ESC) ||
				    ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)) {
					break;
				}
			}
		}

		draw_scraper_box(disp_emu, system_id, (int)total_games - 1, (int)total_games,
		                 "", "", "DOWNLOAD CONCLUIDO COM SUCESSO!", downloaded_count, skipped_count, not_found_count, 100, true, "Recarregando midias no frontend...");
		Sleep(300);

		// Aguardar liberação de tecla/botão e restaurar menu
		scraper_wait_release_and_clear();
		int_restore(save_screen);
		int_update(true);
		return 1;
	} else {
		// Todas as mídias já existiam ou nenhuma encontrada: exibir aviso na tela por 5 segundos e voltar ao menu
		scraper_wait_release_and_clear();

		DWORD start_time = GetTickCount();
		DWORD wait_ms = 5000;

		string status_title = "TODAS AS MIDIAS JA EXISTEM!";
		string status_info = "Todas as midias ja existem.";
		if (downloaded_count == 0 && skipped_count == 0 && not_found_count > 0) {
			status_title = "NENHUMA MIDIA ENCONTRADA!";
			status_info = "Nenhuma midia encontrada.";
		} else if (not_found_count > 0) {
			status_title = "PROCESSAMENTO CONCLUIDO!";
			status_info = "Processamento finalizado.";
		}

		while (true) {
			DWORD elapsed = GetTickCount() - start_time;
			if (elapsed >= wait_ms) break;

			int remaining_s = (int)((wait_ms - elapsed + 999) / 1000);
			if (remaining_s < 1) remaining_s = 1;

			string msg = status_info + " Retornando em " + to_str(remaining_s) + "s... (ou pressione [VOLTAR])";
			draw_scraper_box(disp_emu, system_id, (int)total_games - 1, (int)total_games,
			                 "", "", status_title, downloaded_count, skipped_count, not_found_count, 100, true, msg);

			MSG msg_win;
			while (PeekMessageA(&msg_win, NULL, 0, 0, PM_REMOVE)) {
				TranslateMessage(&msg_win);
				DispatchMessageA(&msg_win);
			}
			play_poll();
			keyb_poll();
			joystickb_poll();
			Sleep(40);
			event_poll();

			// Descarta entradas residuais do acionamento inicial nos primeiros 1.5s
			if (elapsed < 1500) {
				event_clear();
			} else {
				int k = event_pop();
				if (k == EVENT_ESC || k == EVENT_ESCEMULE || k == EVENT_ESC_FORCE ||
				    k == EVENT_ENTER || k == EVENT_SPACE ||
				    event_is_active(EVENT_ESCEMULE) || event_is_active(EVENT_ESC) ||
				    ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)) {
					break;
				}
			}
		}

		// Aguardar liberação de tecla/botão e restaurar menu
		scraper_wait_release_and_clear();
		int_restore(save_screen);
		int_update(true);
		return 0;
	}
}

// =============================================================================
// Persistência de Credenciais EXCLUSIVAMENTE no advmenu.rc
// =============================================================================

string scraper_credentials_format_value(const string& value)
{
	if (value.find(' ') != string::npos || value.find('\t') != string::npos) {
		return "\"" + value + "\"";
	}
	return value;
}

static bool rc_option_match(const string& line, const char* tag)
{
	size_t len = 0;
	while (tag[len] != '\0')
		++len;
	if (line.compare(0, len, tag) != 0)
		return false;
	return line.length() == len || line[len] == ' ' || line[len] == '\t';
}

static bool save_credentials_to_rc(const string& user, const string& pass)
{
	const char* home_rc = file_config_file_home("advmenu.rc");
	string rc_file = (home_rc && *home_rc) ? home_rc : "advmenu.rc";
	string formatted_user = scraper_credentials_format_value(user);
	string formatted_pass = scraper_credentials_format_value(pass);

	vector<string> lines;
	string line;
	ifstream in(rc_file.c_str(), ios::in | ios::binary);
	if (in.good()) {
		while (getline(in, line)) {
			if (!line.empty() && line[line.length() - 1] == '\r')
				line.erase(line.length() - 1);
			lines.push_back(line);
		}
		in.close();
	}

	bool found_user = false;
	bool found_pass = false;
	vector<string> cleaned;
	cleaned.reserve(lines.size());

	for (size_t i = 0; i < lines.size(); ++i) {
		string t = trim(lines[i]);

		// Credenciais de desenvolvedor pertencem ao codigo, nunca ao advmenu.rc.
		// Remove entradas legadas que possam ter sido gravadas por versoes antigas.
		if (rc_option_match(t, "screenscraper_devid") || rc_option_match(t, "screenscraper_devpassword"))
			continue;

		if (rc_option_match(t, "screenscraper_user")) {
			cleaned.push_back("screenscraper_user " + formatted_user);
			found_user = true;
		} else if (rc_option_match(t, "screenscraper_password")) {
			cleaned.push_back("screenscraper_password " + formatted_pass);
			found_pass = true;
		} else {
			cleaned.push_back(lines[i]);
		}
	}
	lines.swap(cleaned);

	if (!found_user) {
		lines.push_back("screenscraper_user " + formatted_user);
	}
	if (!found_pass) {
		lines.push_back("screenscraper_password " + formatted_pass);
	}

	ofstream out(rc_file.c_str(), ios::out | ios::binary);
	if (!out.good())
		return false;
	for (size_t i = 0; i < lines.size(); ++i) {
		out << lines[i] << "\r\n";
	}
	out.close();
	return true;
}

bool scraper_credentials_set(config_state& rs, const string& user, const string& pass)
{
	rs.screenscraper_user = user;
	rs.screenscraper_password = pass;

	extern adv_conf* g_config_context;
	if (g_config_context) {
		string formatted_user = scraper_credentials_format_value(user);
		string formatted_pass = scraper_credentials_format_value(pass);
		conf_string_set(g_config_context, "", "screenscraper_user", formatted_user.c_str());
		conf_string_set(g_config_context, "", "screenscraper_password", formatted_pass.c_str());
	}

	save_credentials_to_rc(user, pass);
	return true;
}

// =============================================================================
// Tela Gráfica de Configuração de Credenciais (Win32)
// =============================================================================

#ifndef CLEARTYPE_QUALITY
#define CLEARTYPE_QUALITY 5
#endif

#define IDC_CRED_LOGIN        1001
#define IDC_CRED_PASS         1002
#define IDC_CRED_SHOW_PASS    1003
#define IDC_CRED_BTN_TEST     1004
#define IDC_CRED_BTN_SAVE     1005
#define IDC_CRED_BTN_CANCEL   1006
#define IDC_CRED_STATUS       1007
#define IDC_CRED_BTN_CLEAR    1008

static HWND g_hCredDlg = NULL;
static HWND g_hCredLogin = NULL;
static HWND g_hCredPass = NULL;
static HWND g_hCredShowPass = NULL;
static HWND g_hCredBtnTest = NULL;
static HWND g_hCredBtnSave = NULL;
static HWND g_hCredBtnCancel = NULL;
static HWND g_hCredBtnClear = NULL;
static HWND g_hCredStatus = NULL;
static HFONT g_hCredFont = NULL;
static HFONT g_hCredFontBold = NULL;
static HFONT g_hCredFontTitle = NULL;
static bool g_bCredSaved = false;
static config_state* g_pCredRS = NULL;

static void do_test_connection(HWND hWnd)
{
	char u_buf[256], p_buf[256];
	GetWindowTextA(g_hCredLogin, u_buf, sizeof(u_buf));
	GetWindowTextA(g_hCredPass, p_buf, sizeof(p_buf));
	string t_user = clean_cred(u_buf);
	string t_pass = clean_cred(p_buf);

	if (t_user.empty() || t_pass.empty()) {
		MessageBoxA(hWnd, "Preencha o login e a senha antes de testar a conexao.", "Aviso", MB_OK | MB_ICONWARNING);
		if (t_user.empty()) SetFocus(g_hCredLogin);
		else SetFocus(g_hCredPass);
		return;
	}

	// Obter credenciais de desenvolvedor embutidas no código
	string devid, devpass;
	scraper_dev_credentials_get(devid, devpass);

	SetWindowTextA(g_hCredStatus, "Conectando ao ScreenScraper.fr...");
	UpdateWindow(g_hCredStatus);

	HCURSOR hOldCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));

	HINTERNET hTestNet = InternetOpenA(SCRAPER_SOFT, INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
	if (!hTestNet) {
		SetCursor(hOldCursor);
		SetWindowTextA(g_hCredStatus, "Erro: Falha no servico WinINet.");
		MessageBoxA(hWnd, "Nao foi possivel inicializar o servico WinINet do Windows.", "Erro", MB_OK | MB_ICONERROR);
		return;
	}

	DWORD timeout_ms = 10000;
	InternetSetOptionA(hTestNet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout_ms, sizeof(timeout_ms));
	InternetSetOptionA(hTestNet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout_ms, sizeof(timeout_ms));
	InternetSetOptionA(hTestNet, INTERNET_OPTION_SEND_TIMEOUT, &timeout_ms, sizeof(timeout_ms));

	string auth_url = "https://api.screenscraper.fr/api2/ssuserInfos.php?devid=" + url_encode(devid)
	                + "&devpassword=" + url_encode(devpass)
	                + "&softname=" + string(SCRAPER_SOFT)
	                + "&output=json&ssid=" + url_encode(t_user)
	                + "&sspassword=" + url_encode(t_pass);

	string auth_resp;
	bool canceled = false;
	bool ok = http_get_string(hTestNet, auth_url, auth_resp, canceled);
	InternetCloseHandle(hTestNet);
	SetCursor(hOldCursor);

	if (ok && is_auth_successful(auth_resp)) {
		SetWindowTextA(g_hCredStatus, "Autenticacao OK! Conexao bem-sucedida.");
		MessageBoxA(hWnd, "Autenticacao realizada com sucesso no ScreenScraper.fr!\nSuas credenciais sao validas.", "ScreenScraper - Sucesso", MB_OK | MB_ICONINFORMATION);
	} else if (auth_resp.find("Erreur de login") != string::npos || auth_resp.find("refuse") != string::npos) {
		SetWindowTextA(g_hCredStatus, "Erro: Usuario ou senha invalidos.");
		MessageBoxA(hWnd, "Falha na autenticacao!\nUsuario ou senha incorretos no screenscraper.fr.", "ScreenScraper - Erro de Login", MB_OK | MB_ICONERROR);
	} else if (auth_resp.find("quotarefu") != string::npos || auth_resp.find("cota") != string::npos) {
		SetWindowTextA(g_hCredStatus, "Aviso: Cota diaria atingida.");
		MessageBoxA(hWnd, "Credenciais corretas, porem a cota diaria de requisicoes foi atingida no screenscraper.fr.", "ScreenScraper - Cota Atingida", MB_OK | MB_ICONWARNING);
	} else {
		SetWindowTextA(g_hCredStatus, "Falha ao conectar no screenscraper.fr.");
		MessageBoxA(hWnd, "Nao foi possivel conectar ao servidor screenscraper.fr.\nVerifique sua conexao com a internet.", "ScreenScraper - Falha de Conexao", MB_OK | MB_ICONERROR);
	}
}

static void do_clear_credentials(HWND hWnd)
{
	if (MessageBoxA(hWnd, "Deseja remover as credenciais salvas do ScreenScraper?", "Remover Credenciais", MB_YESNO | MB_ICONQUESTION) == IDYES) {
		if (g_pCredRS) {
			scraper_credentials_set(*g_pCredRS, "", "");
		}
		SetWindowTextA(g_hCredLogin, "");
		SetWindowTextA(g_hCredPass, "");
		SetWindowTextA(g_hCredStatus, "Credenciais removidas.");
		g_bCredSaved = true;
		MessageBoxA(hWnd, "Credenciais removidas com sucesso!\nO usuario devera adicionar suas proprias credenciais para usar o Scraper.", "ScreenScraper", MB_OK | MB_ICONINFORMATION);
		DestroyWindow(hWnd);
	}
}

static void do_save_credentials(HWND hWnd)
{
	char u_buf[256], p_buf[256];
	GetWindowTextA(g_hCredLogin, u_buf, sizeof(u_buf));
	GetWindowTextA(g_hCredPass, p_buf, sizeof(p_buf));
	string t_user = trim(u_buf);
	string t_pass = trim(p_buf);

	if (t_user.empty() && t_pass.empty()) {
		if (MessageBoxA(hWnd, "Os campos estao vazios. Deseja remover as credenciais salvas do ScreenScraper?", "Remover Credenciais", MB_YESNO | MB_ICONQUESTION) == IDYES) {
			if (g_pCredRS) {
				scraper_credentials_set(*g_pCredRS, "", "");
			}
			g_bCredSaved = true;
			MessageBoxA(hWnd, "Credenciais removidas com sucesso!", "ScreenScraper", MB_OK | MB_ICONINFORMATION);
			DestroyWindow(hWnd);
		} else {
			SetFocus(g_hCredLogin);
		}
		return;
	}

	if (t_user.empty() || t_pass.empty()) {
		MessageBoxA(hWnd, "Por favor, preencha o usuario e a senha.", "Campos Obrigatorios", MB_OK | MB_ICONWARNING);
		if (t_user.empty()) SetFocus(g_hCredLogin);
		else SetFocus(g_hCredPass);
		return;
	}

	if (g_pCredRS) {
		scraper_credentials_set(*g_pCredRS, t_user, t_pass);
	}
	g_bCredSaved = true;
	MessageBoxA(hWnd, "Credenciais salvas com sucesso!\nO Scraper ja esta pronto para baixar midias.", "ScreenScraper", MB_OK | MB_ICONINFORMATION);
	DestroyWindow(hWnd);
}

static LRESULT CALLBACK CredWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_COMMAND: {
		WORD id = LOWORD(wParam);
		WORD code = HIWORD(wParam);
		if (id == IDC_CRED_SHOW_PASS && (code == BN_CLICKED || code == 0)) {
			LRESULT checked = SendMessage(g_hCredShowPass, BM_GETCHECK, 0, 0);
			SendMessage(g_hCredPass, EM_SETPASSWORDCHAR, (checked == BST_CHECKED) ? 0 : (WPARAM)'*', 0);
			InvalidateRect(g_hCredPass, NULL, TRUE);
		} else if (id == IDC_CRED_BTN_TEST) {
			do_test_connection(hWnd);
		} else if (id == IDC_CRED_BTN_SAVE) {
			do_save_credentials(hWnd);
		} else if (id == IDC_CRED_BTN_CLEAR) {
			do_clear_credentials(hWnd);
		} else if (id == IDC_CRED_BTN_CANCEL) {
			DestroyWindow(hWnd);
		}
		break;
	}
	case WM_CLOSE:
		DestroyWindow(hWnd);
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	default:
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}
	return 0;
}

bool run_scraper_credentials_dialog(config_state& rs)
{
	os_internal_window_dialog_begin();

	g_pCredRS = &rs;
	g_bCredSaved = false;

	HINSTANCE hInstance = GetModuleHandle(NULL);
	const char* CLASS_NAME = "AdvMenuScraperCredClass";

	static bool class_registered = false;
	if (!class_registered) {
		WNDCLASSA wc;
		ZeroMemory(&wc, sizeof(wc));
		wc.lpfnWndProc   = CredWndProc;
		wc.hInstance     = hInstance;
		wc.lpszClassName = CLASS_NAME;
		wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
		RegisterClassA(&wc);
		class_registered = true;
	}

	HWND hParent = GetActiveWindow();
	if (!hParent) hParent = GetForegroundWindow();
	if (hParent && IsWindow(hParent)) {
		EnableWindow(hParent, FALSE);
	}

	string cur_user, cur_pass;
	bool has_creds = scraper_credentials_get(rs, cur_user, cur_pass);

	int win_w = 490;
	int win_h = 330;
	RECT wr = { 0, 0, win_w, win_h };
	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
	AdjustWindowRect(&wr, style, FALSE);

	int adj_w = wr.right - wr.left;
	int adj_h = wr.bottom - wr.top;

	int win_x = 0, win_y = 0;
	if (hParent && IsWindow(hParent)) {
		RECT rcP;
		GetWindowRect(hParent, &rcP);
		win_x = rcP.left + (rcP.right - rcP.left - adj_w) / 2;
		win_y = rcP.top + (rcP.bottom - rcP.top - adj_h) / 2;
	} else {
		win_x = (GetSystemMetrics(SM_CXSCREEN) - adj_w) / 2;
		win_y = (GetSystemMetrics(SM_CYSCREEN) - adj_h) / 2;
	}
	if (win_x < 0) win_x = 0;
	if (win_y < 0) win_y = 0;

	const char* dlg_title = has_creds ? "ScreenScraper - Editar Credenciais" : "ScreenScraper - Adicionar Credenciais";

	g_hCredDlg = CreateWindowExA(
		WS_EX_TOPMOST | WS_EX_DLGMODALFRAME,
		CLASS_NAME,
		dlg_title,
		style,
		win_x, win_y, adj_w, adj_h,
		hParent,
		NULL,
		hInstance,
		NULL);

	if (!g_hCredDlg) {
		if (hParent && IsWindow(hParent)) {
			EnableWindow(hParent, TRUE);
		}
		os_internal_window_dialog_end();
		return false;
	}

	g_hCredFont = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
	if (!g_hCredFont) g_hCredFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

	g_hCredFontBold = CreateFontA(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
	if (!g_hCredFontBold) g_hCredFontBold = g_hCredFont;

	g_hCredFontTitle = CreateFontA(-16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
	if (!g_hCredFontTitle) g_hCredFontTitle = g_hCredFontBold;

	// Title label
	HWND hLblTitle = CreateWindowExA(0, "STATIC", "ScreenScraper.fr - Credenciais da API",
		WS_CHILD | WS_VISIBLE, 20, 14, 450, 22, g_hCredDlg, NULL, hInstance, NULL);
	SendMessage(hLblTitle, WM_SETFONT, (WPARAM)g_hCredFontTitle, TRUE);

	// Subtitle label
	HWND hLblSub = CreateWindowExA(0, "STATIC", "Digite seu login e senha para baixar capas, telas, logos e videos.",
		WS_CHILD | WS_VISIBLE, 20, 38, 450, 18, g_hCredDlg, NULL, hInstance, NULL);
	SendMessage(hLblSub, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	// GroupBox
	HWND hGroup = CreateWindowExA(0, "BUTTON", "Dados de Acesso",
		WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 15, 65, 460, 150, g_hCredDlg, NULL, hInstance, NULL);
	SendMessage(hGroup, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	// Login Label & Edit
	HWND hLblUser = CreateWindowExA(0, "STATIC", "Login / Usuario:",
		WS_CHILD | WS_VISIBLE, 30, 95, 115, 20, g_hCredDlg, NULL, hInstance, NULL);
	SendMessage(hLblUser, WM_SETFONT, (WPARAM)g_hCredFontBold, TRUE);

	g_hCredLogin = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
		150, 93, 305, 23, g_hCredDlg, (HMENU)IDC_CRED_LOGIN, hInstance, NULL);
	SendMessage(g_hCredLogin, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);
	SendMessage(g_hCredLogin, EM_SETLIMITTEXT, 128, 0);

	// Password Label & Edit
	HWND hLblPass = CreateWindowExA(0, "STATIC", "Senha:",
		WS_CHILD | WS_VISIBLE, 30, 130, 115, 20, g_hCredDlg, NULL, hInstance, NULL);
	SendMessage(hLblPass, WM_SETFONT, (WPARAM)g_hCredFontBold, TRUE);

	g_hCredPass = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD,
		150, 128, 305, 23, g_hCredDlg, (HMENU)IDC_CRED_PASS, hInstance, NULL);
	SendMessage(g_hCredPass, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);
	SendMessage(g_hCredPass, EM_SETLIMITTEXT, 128, 0);

	// Checkbox Show Password
	g_hCredShowPass = CreateWindowExA(0, "BUTTON", "Mostrar senha",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
		150, 162, 130, 22, g_hCredDlg, (HMENU)IDC_CRED_SHOW_PASS, hInstance, NULL);
	SendMessage(g_hCredShowPass, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	// Button Test Connection
	g_hCredBtnTest = CreateWindowExA(0, "BUTTON", "Testar Conexao",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
		295, 160, 160, 26, g_hCredDlg, (HMENU)IDC_CRED_BTN_TEST, hInstance, NULL);
	SendMessage(g_hCredBtnTest, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	// Status label
	g_hCredStatus = CreateWindowExA(0, "STATIC", "",
		WS_CHILD | WS_VISIBLE, 20, 225, 450, 20, g_hCredDlg, (HMENU)IDC_CRED_STATUS, hInstance, NULL);
	SendMessage(g_hCredStatus, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	// Buttons: Remover / Salvar / Cancelar
	g_hCredBtnClear = CreateWindowExA(0, "BUTTON", "Remover",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
		15, 252, 95, 32, g_hCredDlg, (HMENU)IDC_CRED_BTN_CLEAR, hInstance, NULL);
	SendMessage(g_hCredBtnClear, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	g_hCredBtnSave = CreateWindowExA(0, "BUTTON", "Salvar",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
		235, 252, 115, 32, g_hCredDlg, (HMENU)IDC_CRED_BTN_SAVE, hInstance, NULL);
	SendMessage(g_hCredBtnSave, WM_SETFONT, (WPARAM)g_hCredFontBold, TRUE);

	g_hCredBtnCancel = CreateWindowExA(0, "BUTTON", "Cancelar",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
		360, 252, 115, 32, g_hCredDlg, (HMENU)IDC_CRED_BTN_CANCEL, hInstance, NULL);
	SendMessage(g_hCredBtnCancel, WM_SETFONT, (WPARAM)g_hCredFont, TRUE);

	// Initial data
	SetWindowTextA(g_hCredLogin, cur_user.c_str());
	SetWindowTextA(g_hCredPass, cur_pass.c_str());

	ShowWindow(g_hCredDlg, SW_SHOW);
	UpdateWindow(g_hCredDlg);

	if (cur_user.empty()) {
		SetFocus(g_hCredLogin);
	} else if (cur_pass.empty()) {
		SetFocus(g_hCredPass);
	} else {
		SetFocus(g_hCredBtnSave);
	}

	MSG msg;
	while (GetMessageA(&msg, NULL, 0, 0)) {
		if (msg.message == WM_KEYDOWN) {
			if (msg.wParam == VK_ESCAPE) {
				DestroyWindow(g_hCredDlg);
				break;
			}
			if (msg.wParam == VK_RETURN) {
				HWND hF = GetFocus();
				if (hF == g_hCredBtnCancel) {
					DestroyWindow(g_hCredDlg);
					break;
				} else if (hF == g_hCredBtnClear) {
					SendMessage(g_hCredDlg, WM_COMMAND, MAKEWPARAM(IDC_CRED_BTN_CLEAR, BN_CLICKED), (LPARAM)g_hCredBtnClear);
					continue;
				} else if (hF == g_hCredBtnTest) {
					SendMessage(g_hCredDlg, WM_COMMAND, MAKEWPARAM(IDC_CRED_BTN_TEST, BN_CLICKED), (LPARAM)g_hCredBtnTest);
					continue;
				} else {
					SendMessage(g_hCredDlg, WM_COMMAND, MAKEWPARAM(IDC_CRED_BTN_SAVE, BN_CLICKED), (LPARAM)g_hCredBtnSave);
					continue;
				}
			}
		}
		if (IsDialogMessageA(g_hCredDlg, &msg)) {
			continue;
		}
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}

	MSG qmsg;
	while (PeekMessageA(&qmsg, NULL, WM_QUIT, WM_QUIT, PM_REMOVE)) {
	}

	if (hParent && IsWindow(hParent)) {
		EnableWindow(hParent, TRUE);
	}
	os_internal_window_dialog_end();

	if (g_hCredFont && g_hCredFont != (HFONT)GetStockObject(DEFAULT_GUI_FONT)) {
		DeleteObject(g_hCredFont);
	}
	if (g_hCredFontBold && g_hCredFontBold != g_hCredFont && g_hCredFontBold != (HFONT)GetStockObject(DEFAULT_GUI_FONT)) {
		DeleteObject(g_hCredFontBold);
	}
	if (g_hCredFontTitle && g_hCredFontTitle != g_hCredFont && g_hCredFontTitle != (HFONT)GetStockObject(DEFAULT_GUI_FONT)) {
		DeleteObject(g_hCredFontTitle);
	}
	g_hCredFont = NULL;
	g_hCredFontBold = NULL;
	g_hCredFontTitle = NULL;
	g_hCredDlg = NULL;

	return g_bCredSaved;
}

// =============================================================================
// Submenu Principal do Scraper (Baixar Mídias / Adicionar ou Editar Credenciais)
// =============================================================================

#define SCRAPER_MENU_CHOICE_DX (35 * int_font_dx_get())

int run_scrappermenu(config_state& rs)
{
	scraper_running_scope scope;
	bool done = false;
	int last_val = 1;
	int res_final = 0;

	do {
		choice_bag ch;
		ch.insert(ch.end(), choice("BAIXAR MIDIAS", 1));

		bool has_creds = scraper_has_credentials(rs);
		if (has_creds) {
			ch.insert(ch.end(), choice("EDITAR CREDENCIAIS", 2));
		} else {
			ch.insert(ch.end(), choice("ADICIONAR CREDENCIAIS", 2));
		}

		choice_bag::iterator i = ch.find_by_value(last_val);
		if (i == ch.end()) i = ch.begin();

		void* save = int_save();
		int key = ch.run(" SCRAPER", SECOND_CHOICE_X + 240, SECOND_CHOICE_Y, SCRAPER_MENU_CHOICE_DX, i);
		int_restore(save);

		if (key == EVENT_ENTER) {
			last_val = i->value_get();
			if (i->value_get() == 1) {
				int r = run_scraper(rs);
				event_clear();
				int_update(true);
				if (r == 1) {
					res_final = 1;
					done = true;
				}
			} else if (i->value_get() == 2) {
				event_clear();
				run_scraper_credentials_dialog(rs);
				event_clear();
				int_update(true);
			}
		} else {
			done = true;
		}
	} while (!done);

	return res_final;
}
