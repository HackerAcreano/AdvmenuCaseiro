/*
 * Editor SYSTEMS.xml para AdvanceMENU Plus
 * Portado de AutoIt (Editar SYSTEMS.au3) para C++ nativo Win32
 */

#ifndef _WIN32_IE
#define _WIN32_IE 0x0501
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif

#include "editor.h"
#include "oswin.h"

#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstdio>

#ifndef CLEARTYPE_QUALITY
#define CLEARTYPE_QUALITY 5
#endif

extern "C" const char* os_internal_sdl_title_get(void);

using namespace std;

// =============================================================================
// Estrutura de Dados
// =============================================================================
struct SystemEmu {
	string name;
	string description;
	string cloneof;
	string manufacturer;
	string year;
	bool fixed; // Fixar posição
};

// =============================================================================
// IDs de Controles e Menus
// =============================================================================
#define IDC_MENU_RELOAD   2001
#define IDC_MENU_SAVE     2002
#define IDC_MENU_EXIT     2003

#define IDC_LISTVIEW      101
#define IDC_GROUP_EDIT    102
#define IDC_IN_NAME       103
#define IDC_IN_DESC       104
#define IDC_IN_CLONE      105
#define IDC_IN_MANU       106
#define IDC_IN_YEAR       107
#define IDC_BTN_APPLY     108

#define IDC_BTN_ADD       109
#define IDC_BTN_REM       110
#define IDC_BTN_UP        111
#define IDC_BTN_DOWN      112
#define IDC_BTN_REN       113
#define IDC_BTN_SAVE      114
#define IDC_BTN_RELOAD    115
#define IDC_STATIC_HINT   116

// =============================================================================
// Variáveis Globais do Editor
// =============================================================================
static string            g_xmlFile;
static string            g_xmlDir;
static vector<SystemEmu> g_data;
static bool              g_bSuppress = false;
static int               g_iLastSel = -1;
static bool              g_bModifiedSaved = false;

static HWND g_hGUI      = NULL;
static HWND g_hListCtrl = NULL;
static HWND g_hInName   = NULL;
static HWND g_hInDesc   = NULL;
static HWND g_hInClone  = NULL;
static HWND g_hInManu   = NULL;
static HWND g_hInYear   = NULL;
static HWND g_hBtnApply = NULL;
static HWND g_hBtnAdd   = NULL;
static HWND g_hBtnRem   = NULL;
static HWND g_hBtnUp    = NULL;
static HWND g_hBtnDown  = NULL;
static HWND g_hBtnRen   = NULL;
static HWND g_hBtnSave  = NULL;
static HWND g_hBtnReload= NULL;
static HFONT g_hFont    = NULL;

// =============================================================================
// Utilitários de String e XML
// =============================================================================
static string trim_str(const string& s)
{
	size_t start = 0;
	while (start < s.length() && (unsigned char)s[start] <= ' ') ++start;
	size_t end = s.length();
	while (end > start && (unsigned char)s[end - 1] <= ' ') --end;
	return s.substr(start, end - start);
}

static string xml_escape(const string& s)
{
	string r;
	r.reserve(s.length() + 16);
	for (size_t i = 0; i < s.length(); ++i) {
		char c = s[i];
		if (c == '&')       r += "&amp;";
		else if (c == '<')  r += "&lt;";
		else if (c == '>')  r += "&gt;";
		else if (c == '"')  r += "&quot;";
		else                r += c;
	}
	return r;
}

static string xml_unescape(const string& s)
{
	string r;
	r.reserve(s.length());
	for (size_t i = 0; i < s.length(); ++i) {
		if (s[i] == '&') {
			if (s.compare(i, 5, "&amp;") == 0)       { r += '&'; i += 4; }
			else if (s.compare(i, 4, "&lt;") == 0)   { r += '<'; i += 3; }
			else if (s.compare(i, 4, "&gt;") == 0)   { r += '>'; i += 3; }
			else if (s.compare(i, 6, "&quot;") == 0) { r += '"'; i += 5; }
			else if (s.compare(i, 6, "&apos;") == 0) { r += '\''; i += 5; }
			else { r += s[i]; }
		} else {
			r += s[i];
		}
	}
	return r;
}

static string extract_tag(const string& body, const string& tag)
{
	string open_tag = "<" + tag + ">";
	string close_tag = "</" + tag + ">";
	size_t s = body.find(open_tag);
	if (s == string::npos) {
		string empty_tag = "<" + tag + "/>";
		if (body.find(empty_tag) != string::npos) return "";
		return "";
	}
	s += open_tag.length();
	size_t e = body.find(close_tag, s);
	if (e == string::npos) return "";
	return body.substr(s, e - s);
}

static string strip_number_prefix(const string& s)
{
	size_t i = 0;
	while (i < s.length() && (s[i] == ' ' || s[i] == '\t')) ++i;
	if (i < s.length() && s[i] == '(') {
		size_t j = i + 1;
		while (j < s.length() && isdigit((unsigned char)s[j])) ++j;
		if (j > i + 1 && j < s.length() && s[j] == ')') {
			size_t k = j + 1;
			while (k < s.length() && (s[k] == ' ' || s[k] == '\t')) ++k;
			return s.substr(k);
		}
	}
	return s;
}

static string get_ctrl_text(HWND hwnd)
{
	int len = GetWindowTextLengthA(hwnd);
	if (len <= 0) return "";
	vector<char> buf(len + 1, 0);
	GetWindowTextA(hwnd, &buf[0], len + 1);
	return string(&buf[0]);
}

static void set_ctrl_text(HWND hwnd, const string& text)
{
	SetWindowTextA(hwnd, text.c_str());
}

static bool string_iequals(const string& a, const string& b)
{
	if (a.length() != b.length()) return false;
	for (size_t i = 0; i < a.length(); ++i) {
		if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
			return false;
	}
	return true;
}

static bool is_valid_emulator_name(const string& name)
{
	if (name.empty() || name[0] == '_') return false;

	static const char* invalid_tokens[] = {
		"roms", "roms_filter", "layout", "altss", "flyers",
		"cabinets", "icons", "marquees", "titles", "default_marquee",
		"help", "start", "name_exibition", "removed", "include", "attrib",
		NULL
	};
	for (int i = 0; invalid_tokens[i]; ++i) {
		if (string_iequals(name, invalid_tokens[i])) return false;
	}
	return true;
}

// =============================================================================
// Leitura e Escrita de XML
// =============================================================================
static bool LoadXML()
{
	ifstream in(g_xmlFile.c_str(), ios::in | ios::binary);
	if (!in.good()) return false;

	string content((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
	in.close();

	g_data.clear();
	size_t pos = 0;
	while (true) {
		size_t emu_start = content.find("<emu", pos);
		if (emu_start == string::npos) break;

		size_t emu_tag_end = content.find(">", emu_start);
		if (emu_tag_end == string::npos) break;

		size_t emu_end = content.find("</emu>", emu_tag_end);
		if (emu_end == string::npos) break;

		string emu_header = content.substr(emu_start, emu_tag_end - emu_start);
		string emu_body = content.substr(emu_tag_end + 1, emu_end - (emu_tag_end + 1));

		string emu_name;
		size_t name_pos = emu_header.find("name=\"");
		if (name_pos != string::npos) {
			size_t val_start = name_pos + 6;
			size_t val_end = emu_header.find("\"", val_start);
			if (val_end != string::npos) {
				emu_name = xml_unescape(emu_header.substr(val_start, val_end - val_start));
			}
		}

		if (!is_valid_emulator_name(emu_name)) {
			pos = emu_end + 6;
			continue;
		}

		SystemEmu entry;
		entry.name         = emu_name;
		entry.description  = xml_unescape(extract_tag(emu_body, "description"));
		entry.cloneof      = xml_unescape(extract_tag(emu_body, "cloneof"));
		entry.manufacturer = xml_unescape(extract_tag(emu_body, "manufacturer"));
		entry.year         = xml_unescape(extract_tag(emu_body, "year"));
		entry.fixed        = false;

		g_data.push_back(entry);
		pos = emu_end + 6;
	}

	return true;
}

static bool SaveXML()
{
	ostringstream out;
	out << "<?xml version=\"1.0\"?>\r\n";
	out << "<menu>\r\n";
	for (size_t i = 0; i < g_data.size(); ++i) {
		out << "      <emu name=\"" << xml_escape(g_data[i].name) << "\">\r\n";
		out << "              <description>"   << xml_escape(g_data[i].description)   << "</description>\r\n";
		out << "              <cloneof>"       << xml_escape(g_data[i].cloneof)       << "</cloneof>\r\n";
		out << "              <manufacturer>" << xml_escape(g_data[i].manufacturer) << "</manufacturer>\r\n";
		out << "              <year>"         << xml_escape(g_data[i].year)         << "</year>\r\n";
		out << "      </emu>\r\n";
	}
	out << "</menu>\r\n";

	string bak = g_xmlFile + ".bak";
	CopyFileA(g_xmlFile.c_str(), bak.c_str(), FALSE);

	ofstream f(g_xmlFile.c_str(), ios::out | ios::binary);
	if (!f.good()) return false;
	string s = out.str();
	f.write(s.data(), s.size());
	f.close();
	g_bModifiedSaved = true;
	return true;
}

// =============================================================================
// Leitura de emuladores do advmenu.rc (para criar se não existir ou atualizar)
// =============================================================================
static vector<string> load_emuladores_from_rc(const string& rc_path)
{
	vector<string> result;
	ifstream f(rc_path.c_str());
	if (!f.good()) return result;

	string line;
	while (getline(f, line)) {
		line = trim_str(line);
		if (line.empty() || line[0] == '#') continue;
		// A diretiva deve ser estritamente "emulator" seguida de espaco ou tab
		if (line.compare(0, 8, "emulator") == 0 && line.length() > 8 && (line[8] == ' ' || line[8] == '\t')) {
			size_t p = 8;
			while (p < line.length() && (line[p] == ' ' || line[p] == '\t')) ++p;
			if (p < line.length()) {
				string emu_name;
				if (line[p] == '"') {
					size_t q = line.find('"', p + 1);
					if (q != string::npos) {
						emu_name = line.substr(p + 1, q - p - 1);
					}
				} else {
					size_t q = p;
					while (q < line.length() && line[q] != ' ' && line[q] != '\t') ++q;
					emu_name = line.substr(p, q - p);
				}
				if (is_valid_emulator_name(emu_name)) {
					bool exists = false;
					for (size_t i = 0; i < result.size(); ++i) {
						if (string_iequals(result[i], emu_name)) { exists = true; break; }
					}
					if (!exists) result.push_back(emu_name);
				}
			}
		}
	}
	return result;
}

static string find_rc_file()
{
	const char* candidates[] = {
		"advmenu.rc",
		".\\advmenu.rc",
		"..\\advmenu.rc",
		NULL
	};
	for (int i = 0; candidates[i]; ++i) {
		if (GetFileAttributesA(candidates[i]) != INVALID_FILE_ATTRIBUTES)
			return candidates[i];
	}
	return "";
}

// =============================================================================
// Preparação do arquivo SYSTEMS.xml (cria se não existir, atualiza se existir)
// =============================================================================
static void prepare_systems_xml(const string& xml_dir_path, const vector<string>& emu_list_from_rc)
{
	g_xmlDir = xml_dir_path;
	if (g_xmlDir.empty()) {
		// Tenta ler de advmenu.rc
		string rc_file = find_rc_file();
		if (!rc_file.empty()) {
			ifstream f(rc_file.c_str());
			if (f.good()) {
				string line;
				while (getline(f, line)) {
					line = trim_str(line);
					if (line.empty() || line[0] == '#') continue;
					if (line.compare(0, 7, "xml_dir") == 0) {
						size_t p = 7;
						while (p < line.length() && (line[p] == ' ' || line[p] == '\t')) ++p;
						if (p < line.length()) {
							if (line[p] == '"') {
								size_t q = line.find('"', p + 1);
								if (q != string::npos) g_xmlDir = line.substr(p + 1, q - p - 1);
							} else {
								size_t q = p;
								while (q < line.length() && line[q] != ' ' && line[q] != '\t') ++q;
								g_xmlDir = line.substr(p, q - p);
							}
						}
						break;
					}
				}
			}
		}
	}

	if (g_xmlDir.empty() || g_xmlDir == "default") {
		if (GetFileAttributesA(".\\Listas") != INVALID_FILE_ATTRIBUTES) {
			g_xmlDir = ".\\Listas";
		} else if (GetFileAttributesA("Listas") != INVALID_FILE_ATTRIBUTES) {
			g_xmlDir = "Listas";
		} else if (GetFileAttributesA("..\\Listas") != INVALID_FILE_ATTRIBUTES) {
			g_xmlDir = "..\\Listas";
		} else {
			g_xmlDir = ".\\Listas";
		}
	}

	// Normaliza separadores de caminho
	for (size_t i = 0; i < g_xmlDir.length(); ++i) {
		if (g_xmlDir[i] == '/') g_xmlDir[i] = '\\';
	}
	while (!g_xmlDir.empty() && (g_xmlDir[g_xmlDir.length() - 1] == '\\')) {
		g_xmlDir.erase(g_xmlDir.length() - 1);
	}

	// Cria o diretório de listas se não existir
	CreateDirectoryA(g_xmlDir.c_str(), NULL);

	// Tenta localizar SYSTEMS.xml ou systems.xml
	string candidate1 = g_xmlDir + "\\SYSTEMS.xml";
	string candidate2 = g_xmlDir + "\\systems.xml";
	if (GetFileAttributesA(candidate1.c_str()) != INVALID_FILE_ATTRIBUTES) {
		g_xmlFile = candidate1;
	} else if (GetFileAttributesA(candidate2.c_str()) != INVALID_FILE_ATTRIBUTES) {
		g_xmlFile = candidate2;
	} else {
		g_xmlFile = candidate1;
	}

	// Obtém lista de emuladores para preenchimento / atualização
	vector<string> emu_list = emu_list_from_rc;
	if (emu_list.empty()) {
		string rc_file = find_rc_file();
		if (!rc_file.empty()) {
			emu_list = load_emuladores_from_rc(rc_file);
		}
	}

	// Filtra a lista para garantir que apenas nomes validos sejam considerados
	vector<string> clean_emu_list;
	for (size_t i = 0; i < emu_list.size(); ++i) {
		if (is_valid_emulator_name(emu_list[i])) {
			clean_emu_list.push_back(emu_list[i]);
		}
	}
	emu_list = clean_emu_list;

	bool file_exists = (GetFileAttributesA(g_xmlFile.c_str()) != INVALID_FILE_ATTRIBUTES);
	if (!file_exists) {
		// Arquivo não existe: cria novo a partir dos emuladores
		g_data.clear();
		for (size_t i = 0; i < emu_list.size(); ++i) {
			SystemEmu entry;
			entry.name = emu_list[i];
			char buf[32];
			snprintf(buf, sizeof(buf), "(%02u)", (unsigned)(i + 1));
			entry.description = string(buf) + emu_list[i];
			entry.cloneof = "";
			entry.manufacturer = "";
			entry.year = "";
			entry.fixed = false;
			g_data.push_back(entry);
		}
		if (g_data.empty()) {
			SystemEmu entry;
			entry.name = "ARCADE";
			entry.description = "(01)ARCADE";
			entry.cloneof = "";
			entry.manufacturer = "";
			entry.year = "";
			entry.fixed = false;
			g_data.push_back(entry);
		}
		SaveXML();
	} else {
		// Arquivo existe: carrega e atualiza com novos emuladores caso faltem
		LoadXML();
		bool updated = false;
		for (size_t i = 0; i < emu_list.size(); ++i) {
			bool exists = false;
			for (size_t j = 0; j < g_data.size(); ++j) {
				if (string_iequals(g_data[j].name, emu_list[i])) {
					exists = true;
					break;
				}
			}
			if (!exists) {
				SystemEmu entry;
				entry.name = emu_list[i];
				entry.description = emu_list[i];
				entry.cloneof = "";
				entry.manufacturer = "";
				entry.year = "";
				entry.fixed = false;
				g_data.push_back(entry);
				updated = true;
			}
		}
		if (updated) {
			// Renumera incluindo os novos itens
			for (size_t i = 0; i < g_data.size(); ++i) {
				string desc = strip_number_prefix(g_data[i].description);
				char buf[32];
				snprintf(buf, sizeof(buf), "(%02u)", (unsigned)(i + 1));
				g_data[i].description = string(buf) + desc;
			}
			SaveXML();
		}
	}
}

// =============================================================================
// Operações da Interface e ListView
// =============================================================================
static int GetSelectedIndex()
{
	int count = ListView_GetItemCount(g_hListCtrl);
	for (int i = 0; i < count; ++i) {
		if (ListView_GetItemState(g_hListCtrl, i, LVIS_SELECTED) & LVIS_SELECTED)
			return i;
	}
	return -1;
}

static void SyncCheckboxes()
{
	int count = ListView_GetItemCount(g_hListCtrl);
	for (int i = 0; i < count && i < (int)g_data.size(); ++i) {
		g_data[i].fixed = (ListView_GetCheckState(g_hListCtrl, i) != 0);
	}
}

static void LoadSelectedIntoFields()
{
	int iSel = GetSelectedIndex();
	if (iSel == g_iLastSel) return;

	// Auto-aplica edição pendente ao item anterior
	if (g_iLastSel >= 0 && g_iLastSel < (int)g_data.size() && !g_bSuppress) {
		g_data[g_iLastSel].name         = get_ctrl_text(g_hInName);
		g_data[g_iLastSel].description  = get_ctrl_text(g_hInDesc);
		g_data[g_iLastSel].cloneof      = get_ctrl_text(g_hInClone);
		g_data[g_iLastSel].manufacturer = get_ctrl_text(g_hInManu);
		g_data[g_iLastSel].year         = get_ctrl_text(g_hInYear);

		g_bSuppress = true;
		ListView_SetItemText(g_hListCtrl, g_iLastSel, 1, (char*)g_data[g_iLastSel].name.c_str());
		ListView_SetItemText(g_hListCtrl, g_iLastSel, 2, (char*)g_data[g_iLastSel].description.c_str());
		ListView_SetItemText(g_hListCtrl, g_iLastSel, 3, (char*)g_data[g_iLastSel].cloneof.c_str());
		ListView_SetItemText(g_hListCtrl, g_iLastSel, 4, (char*)g_data[g_iLastSel].manufacturer.c_str());
		ListView_SetItemText(g_hListCtrl, g_iLastSel, 5, (char*)g_data[g_iLastSel].year.c_str());
		g_bSuppress = false;
	}

	g_iLastSel = iSel;
	g_bSuppress = true;
	if (iSel < 0) {
		set_ctrl_text(g_hInName, "");
		set_ctrl_text(g_hInDesc, "");
		set_ctrl_text(g_hInClone, "");
		set_ctrl_text(g_hInManu, "");
		set_ctrl_text(g_hInYear, "");
	} else {
		set_ctrl_text(g_hInName,  g_data[iSel].name);
		set_ctrl_text(g_hInDesc,  g_data[iSel].description);
		set_ctrl_text(g_hInClone, g_data[iSel].cloneof);
		set_ctrl_text(g_hInManu,  g_data[iSel].manufacturer);
		set_ctrl_text(g_hInYear,  g_data[iSel].year);
	}
	g_bSuppress = false;
}

static void ApplyEditInternal()
{
	int iSel = GetSelectedIndex();
	if (iSel < 0 || iSel >= (int)g_data.size()) return;

	g_data[iSel].name         = get_ctrl_text(g_hInName);
	g_data[iSel].description  = get_ctrl_text(g_hInDesc);
	g_data[iSel].cloneof      = get_ctrl_text(g_hInClone);
	g_data[iSel].manufacturer = get_ctrl_text(g_hInManu);
	g_data[iSel].year         = get_ctrl_text(g_hInYear);

	g_bSuppress = true;
	ListView_SetItemText(g_hListCtrl, iSel, 1, (char*)g_data[iSel].name.c_str());
	ListView_SetItemText(g_hListCtrl, iSel, 2, (char*)g_data[iSel].description.c_str());
	ListView_SetItemText(g_hListCtrl, iSel, 3, (char*)g_data[iSel].cloneof.c_str());
	ListView_SetItemText(g_hListCtrl, iSel, 4, (char*)g_data[iSel].manufacturer.c_str());
	ListView_SetItemText(g_hListCtrl, iSel, 5, (char*)g_data[iSel].year.c_str());
	g_bSuppress = false;
}

static void RefreshList()
{
	SyncCheckboxes();
	SendMessage(g_hListCtrl, WM_SETREDRAW, FALSE, 0);
	g_bSuppress = true;
	ListView_DeleteAllItems(g_hListCtrl);

	for (size_t i = 0; i < g_data.size(); ++i) {
		LVITEMA lvi;
		ZeroMemory(&lvi, sizeof(lvi));
		lvi.mask = LVIF_TEXT;
		lvi.iItem = (int)i;
		lvi.iSubItem = 0;
		lvi.pszText = (char*)"";
		ListView_InsertItem(g_hListCtrl, &lvi);

		ListView_SetItemText(g_hListCtrl, (int)i, 1, (char*)g_data[i].name.c_str());
		ListView_SetItemText(g_hListCtrl, (int)i, 2, (char*)g_data[i].description.c_str());
		ListView_SetItemText(g_hListCtrl, (int)i, 3, (char*)g_data[i].cloneof.c_str());
		ListView_SetItemText(g_hListCtrl, (int)i, 4, (char*)g_data[i].manufacturer.c_str());
		ListView_SetItemText(g_hListCtrl, (int)i, 5, (char*)g_data[i].year.c_str());

		if (g_data[i].fixed) {
			ListView_SetCheckState(g_hListCtrl, (int)i, TRUE);
		}
	}

	g_bSuppress = false;
	g_iLastSel = -1;
	SendMessage(g_hListCtrl, WM_SETREDRAW, TRUE, 0);
	InvalidateRect(g_hListCtrl, NULL, TRUE);
	UpdateWindow(g_hListCtrl);

	LoadSelectedIntoFields();
}

static void SelectItem(int index)
{
	int n = (int)g_data.size();
	if (index < 0 || index >= n) return;

	g_bSuppress = true;
	ListView_SetItemState(g_hListCtrl, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	ListView_EnsureVisible(g_hListCtrl, index, FALSE);
	SetFocus(g_hListCtrl);
	g_bSuppress = false;

	g_iLastSel = -1;
	LoadSelectedIntoFields();
}

static void AutoRenumber()
{
	for (size_t i = 0; i < g_data.size(); ++i) {
		string desc = strip_number_prefix(g_data[i].description);
		char buf[32];
		snprintf(buf, sizeof(buf), "(%02u)", (unsigned)(i + 1));
		g_data[i].description = string(buf) + desc;
	}
}

static void MoveItem(int dir)
{
	ApplyEditInternal();
	SyncCheckboxes();

	int iSel = GetSelectedIndex();
	if (iSel < 0) return;

	int iTarget = iSel + dir;
	if (iTarget < 0 || iTarget >= (int)g_data.size()) return;

	if (g_data[iSel].fixed)    return; // item atual fixado -> não move
	if (g_data[iTarget].fixed) return; // vizinho fixado -> não empurra

	std::swap(g_data[iSel], g_data[iTarget]);

	AutoRenumber();
	RefreshList();
	SelectItem(iTarget);
}

static void AddItem()
{
	ApplyEditInternal();
	SyncCheckboxes();

	SystemEmu entry;
	entry.name         = "NOVOSISTEMA";
	entry.description  = "NOVO SISTEMA";
	entry.cloneof      = "";
	entry.manufacturer = "";
	entry.year         = "";
	entry.fixed        = false;

	g_data.push_back(entry);

	AutoRenumber();
	RefreshList();
	SelectItem((int)g_data.size() - 1);
}

static void RemoveItem()
{
	ApplyEditInternal();
	SyncCheckboxes();

	int iSel = GetSelectedIndex();
	if (iSel < 0) return;

	if (g_data.size() <= 1) {
		MessageBoxW(g_hGUI, L"N\u00e3o \u00e9 poss\u00edvel remover o \u00faltimo item.", L"Info", MB_OK | MB_ICONWARNING);
		return;
	}

	string msg = "Remover \"" + g_data[iSel].name + "\"?";
	if (MessageBoxA(g_hGUI, msg.c_str(), "Remover", MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	g_data.erase(g_data.begin() + iSel);

	AutoRenumber();
	RefreshList();
	if (iSel >= (int)g_data.size()) iSel = (int)g_data.size() - 1;
	SelectItem(iSel);
}

static void Renumber()
{
	ApplyEditInternal();
	SyncCheckboxes();

	if (MessageBoxW(g_hGUI, L"Atualizar o prefixo (NN) das descri\u00e7\u00f5es conforme a ordem atual?",
	                L"Renumerar", MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	AutoRenumber();
	RefreshList();
}

// =============================================================================
// Janela WndProc
// =============================================================================
static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_CREATE:
		break;

	case WM_COMMAND: {
		WORD id = LOWORD(wParam);
		switch (id) {
		case IDC_MENU_EXIT:
			PostMessage(hWnd, WM_CLOSE, 0, 0);
			break;

		case IDC_MENU_SAVE:
		case IDC_BTN_SAVE:
			ApplyEditInternal();
			SyncCheckboxes();
			if (SaveXML()) {
				string ok_msg = "Arquivo salvo com sucesso em:\r\n" + g_xmlFile;
				MessageBoxA(hWnd, ok_msg.c_str(), "OK", MB_OK | MB_ICONINFORMATION);
			} else {
				MessageBoxA(hWnd, "Falha ao salvar o arquivo!", "Erro", MB_OK | MB_ICONERROR);
			}
			break;

		case IDC_MENU_RELOAD:
		case IDC_BTN_RELOAD:
			if (MessageBoxW(hWnd, L"Descartar altera\u00e7\u00f5es e recarregar do disco?",
			                L"Recarregar", MB_YESNO | MB_ICONQUESTION) == IDYES) {
				LoadXML();
				RefreshList();
			}
			break;

		case IDC_BTN_APPLY:
			ApplyEditInternal();
			break;

		case IDC_BTN_ADD:
			AddItem();
			break;

		case IDC_BTN_REM:
			RemoveItem();
			break;

		case IDC_BTN_UP:
			MoveItem(-1);
			break;

		case IDC_BTN_DOWN:
			MoveItem(1);
			break;

		case IDC_BTN_REN:
			Renumber();
			break;
		}
		break;
	}

	case WM_NOTIFY: {
		NMHDR* pnm = (NMHDR*)lParam;
		if (pnm->hwndFrom == g_hListCtrl) {
			if (pnm->code == LVN_ITEMCHANGED) {
				NMLISTVIEW* pnmv = (NMLISTVIEW*)lParam;
				if (!g_bSuppress && (pnmv->uChanged & LVIF_STATE)) {
					UINT oldState = (pnmv->uOldState & LVIS_STATEIMAGEMASK) >> 12;
					UINT newState = (pnmv->uNewState & LVIS_STATEIMAGEMASK) >> 12;
					if (oldState != newState && newState != 0) {
						if (pnmv->iItem >= 0 && pnmv->iItem < (int)g_data.size()) {
							g_data[pnmv->iItem].fixed = (newState == 2);
						}
					}
					if ((pnmv->uNewState & LVIS_SELECTED) != (pnmv->uOldState & LVIS_SELECTED)) {
						LoadSelectedIntoFields();
					}
				}
			}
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

// =============================================================================
// Ponto de entrada da GUI
// =============================================================================
bool run_systems_editor(const string& xml_dir_path, const vector<string>& emu_list_from_rc)
{
	os_internal_window_dialog_begin();
	g_bModifiedSaved = false;
	prepare_systems_xml(xml_dir_path, emu_list_from_rc);

	// Inicializa Common Controls (ListView)
	INITCOMMONCONTROLSEX icex;
	icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
	icex.dwICC  = ICC_LISTVIEW_CLASSES;
	InitCommonControlsEx(&icex);

	HINSTANCE hInstance = GetModuleHandle(NULL);
	const char* CLASS_NAME = "AdvMenuSystemsEditorClass";

	WNDCLASSA wc;
	ZeroMemory(&wc, sizeof(wc));
	wc.lpfnWndProc   = WndProc;
	wc.hInstance     = hInstance;
	wc.lpszClassName = CLASS_NAME;
	wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
	RegisterClassA(&wc);

	// Menu
	HMENU hMenuBar = CreateMenu();
	HMENU hMenuFile = CreatePopupMenu();
	AppendMenuA(hMenuFile, MF_STRING, IDC_MENU_RELOAD, "&Recarregar\tCtrl+R");
	AppendMenuA(hMenuFile, MF_STRING, IDC_MENU_SAVE,   "&Salvar\tCtrl+S");
	AppendMenuA(hMenuFile, MF_SEPARATOR, 0, NULL);
	AppendMenuA(hMenuFile, MF_STRING, IDC_MENU_EXIT,   "Sai&r\tAlt+F4");
	AppendMenuA(hMenuBar, MF_POPUP, (UINT_PTR)hMenuFile, "&Arquivo");

	// Janela principal com área cliente de 940x650
	RECT wr = { 0, 0, 940, 650 };
	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	AdjustWindowRect(&wr, style, TRUE);

	int win_w = wr.right - wr.left;
	int win_h = wr.bottom - wr.top;
	int screen_w = GetSystemMetrics(SM_CXSCREEN);
	int screen_h = GetSystemMetrics(SM_CYSCREEN);
	int win_x = (screen_w - win_w) / 2;
	int win_y = (screen_h - win_h) / 2;
	if (win_x < 0) win_x = 0;
	if (win_y < 0) win_y = 0;

	HWND hParent = GetActiveWindow();
	if (!hParent) hParent = GetForegroundWindow();
	if (hParent && IsWindow(hParent)) {
		EnableWindow(hParent, FALSE);
	}

	char win_title[256];
	win_title[0] = '\0';
	if (hParent && IsWindow(hParent)) {
		GetWindowTextA(hParent, win_title, sizeof(win_title));
	}
	if (win_title[0] == '\0') {
		const char* adv_title = os_internal_sdl_title_get();
		if (adv_title && adv_title[0] != '\0') {
			strncpy(win_title, adv_title, sizeof(win_title) - 1);
			win_title[sizeof(win_title) - 1] = '\0';
		}
	}
	if (win_title[0] == '\0') {
#ifdef ADV_VERSION
		snprintf(win_title, sizeof(win_title), "AdvMenuPlus By GD Games %s", ADV_VERSION);
#else
		snprintf(win_title, sizeof(win_title), "AdvMenuPlus By GD Games");
#endif
	}

	g_hGUI = CreateWindowExA(
		WS_EX_TOPMOST | WS_EX_APPWINDOW,
		CLASS_NAME,
		win_title,
		style,
		win_x, win_y, win_w, win_h,
		hParent,
		hMenuBar,
		hInstance,
		NULL
	);

	if (!g_hGUI) {
		if (hParent && IsWindow(hParent))
			EnableWindow(hParent, TRUE);
		os_internal_window_dialog_end();
		return false;
	}

	// Fonte moderna para os controles
	g_hFont = CreateFontA(
		-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI"
	);
	if (!g_hFont) {
		g_hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
	}

	// 1. ListView
	g_hListCtrl = CreateWindowExA(
		0, WC_LISTVIEWA, "",
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_HSCROLL |
		LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
		10, 10, 920, 420,
		g_hGUI, (HMENU)IDC_LISTVIEW, hInstance, NULL
	);
	ListView_SetExtendedListViewStyle(g_hListCtrl,
		LVS_EX_FULLROWSELECT | LVS_EX_CHECKBOXES | LVS_EX_GRIDLINES);

	// Colunas do ListView
	LVCOLUMNA col;
	ZeroMemory(&col, sizeof(col));
	col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

	col.cx = 55;  col.pszText = (char*)"Fixar";        col.iSubItem = 0; ListView_InsertColumn(g_hListCtrl, 0, &col);
	col.cx = 160; col.pszText = (char*)"Emu Name";     col.iSubItem = 1; ListView_InsertColumn(g_hListCtrl, 1, &col);
	col.cx = 340; col.pszText = (char*)"Description";  col.iSubItem = 2; ListView_InsertColumn(g_hListCtrl, 2, &col);
	col.cx = 100; col.pszText = (char*)"Cloneof";      col.iSubItem = 3; ListView_InsertColumn(g_hListCtrl, 3, &col);
	col.cx = 150; col.pszText = (char*)"Manufacturer"; col.iSubItem = 4; ListView_InsertColumn(g_hListCtrl, 4, &col);
	col.cx = 80;  col.pszText = (char*)"Year";         col.iSubItem = 5; ListView_InsertColumn(g_hListCtrl, 5, &col);

	SendMessage(g_hListCtrl, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	// 2. Painel de edição (GroupBox)
	HWND hGroup = CreateWindowExA(0, "BUTTON", "Editar item selecionado",
		WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
		10, 440, 920, 110, g_hGUI, (HMENU)IDC_GROUP_EDIT, hInstance, NULL);
	SendMessage(hGroup, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	// Labels e Inputs
	HWND hLblName = CreateWindowExA(0, "STATIC", "Name:", WS_CHILD | WS_VISIBLE,
		25, 468, 60, 20, g_hGUI, NULL, hInstance, NULL);
	SendMessage(hLblName, WM_SETFONT, (WPARAM)g_hFont, TRUE);
	g_hInName = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
		90, 465, 210, 22, g_hGUI, (HMENU)IDC_IN_NAME, hInstance, NULL);
	SendMessage(g_hInName, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	HWND hLblDesc = CreateWindowExA(0, "STATIC", "Description:", WS_CHILD | WS_VISIBLE,
		315, 468, 70, 20, g_hGUI, NULL, hInstance, NULL);
	SendMessage(hLblDesc, WM_SETFONT, (WPARAM)g_hFont, TRUE);
	g_hInDesc = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
		390, 465, 320, 22, g_hGUI, (HMENU)IDC_IN_DESC, hInstance, NULL);
	SendMessage(g_hInDesc, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	HWND hLblClone = CreateWindowExA(0, "STATIC", "Cloneof:", WS_CHILD | WS_VISIBLE,
		25, 500, 60, 20, g_hGUI, NULL, hInstance, NULL);
	SendMessage(hLblClone, WM_SETFONT, (WPARAM)g_hFont, TRUE);
	g_hInClone = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
		90, 497, 210, 22, g_hGUI, (HMENU)IDC_IN_CLONE, hInstance, NULL);
	SendMessage(g_hInClone, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	HWND hLblManu = CreateWindowExA(0, "STATIC", "Manufacturer:", WS_CHILD | WS_VISIBLE,
		315, 500, 80, 20, g_hGUI, NULL, hInstance, NULL);
	SendMessage(hLblManu, WM_SETFONT, (WPARAM)g_hFont, TRUE);
	g_hInManu = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
		400, 497, 200, 22, g_hGUI, (HMENU)IDC_IN_MANU, hInstance, NULL);
	SendMessage(g_hInManu, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	HWND hLblYear = CreateWindowExA(0, "STATIC", "Year:", WS_CHILD | WS_VISIBLE,
		615, 500, 40, 20, g_hGUI, NULL, hInstance, NULL);
	SendMessage(hLblYear, WM_SETFONT, (WPARAM)g_hFont, TRUE);
	g_hInYear = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
		660, 497, 70, 22, g_hGUI, (HMENU)IDC_IN_YEAR, hInstance, NULL);
	SendMessage(g_hInYear, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnApply = CreateWindowExA(0, "BUTTON", "Aplicar Edi\xe7\xe3o", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		750, 495, 150, 28, g_hGUI, (HMENU)IDC_BTN_APPLY, hInstance, NULL);
	SetWindowTextW(g_hBtnApply, L"Aplicar Edi\u00e7\u00e3o");
	SendMessage(g_hBtnApply, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	// 3. Botões inferiores
	g_hBtnAdd = CreateWindowExA(0, "BUTTON", "Adicionar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		10, 565, 90, 30, g_hGUI, (HMENU)IDC_BTN_ADD, hInstance, NULL);
	SendMessage(g_hBtnAdd, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnRem = CreateWindowExA(0, "BUTTON", "Remover", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		110, 565, 90, 30, g_hGUI, (HMENU)IDC_BTN_REM, hInstance, NULL);
	SendMessage(g_hBtnRem, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnUp = CreateWindowExA(0, "BUTTON", "Subir", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		220, 565, 90, 30, g_hGUI, (HMENU)IDC_BTN_UP, hInstance, NULL);
	SendMessage(g_hBtnUp, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnDown = CreateWindowExA(0, "BUTTON", "Descer", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		320, 565, 90, 30, g_hGUI, (HMENU)IDC_BTN_DOWN, hInstance, NULL);
	SendMessage(g_hBtnDown, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnRen = CreateWindowExA(0, "BUTTON", "Renumerar (01)...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		430, 565, 130, 30, g_hGUI, (HMENU)IDC_BTN_REN, hInstance, NULL);
	SendMessage(g_hBtnRen, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnSave = CreateWindowExA(0, "BUTTON", "Salvar XML", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		640, 565, 140, 30, g_hGUI, (HMENU)IDC_BTN_SAVE, hInstance, NULL);
	SendMessage(g_hBtnSave, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	g_hBtnReload = CreateWindowExA(0, "BUTTON", "Recarregar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		790, 565, 140, 30, g_hGUI, (HMENU)IDC_BTN_RELOAD, hInstance, NULL);
	SendMessage(g_hBtnReload, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	// Dica
	HWND hHint = CreateWindowExA(0, "STATIC",
		"Dica: marque 'Fixar' para travar a posi\xe7\xe3o. Subir/Descer/Adicionar/Remover atualizam automaticamente os prefixos (NN).",
		WS_CHILD | WS_VISIBLE,
		10, 610, 920, 20, g_hGUI, (HMENU)IDC_STATIC_HINT, hInstance, NULL);
	SetWindowTextW(hHint, L"Dica: marque 'Fixar' para travar a posi\u00e7\u00e3o. Subir/Descer/Adicionar/Remover atualizam automaticamente os prefixos (NN).");
	SendMessage(hHint, WM_SETFONT, (WPARAM)g_hFont, TRUE);

	RefreshList();

	ShowWindow(g_hGUI, SW_SHOW);
	UpdateWindow(g_hGUI);

	// Loop de mensagens
	MSG msg;
	while (GetMessageA(&msg, NULL, 0, 0)) {
		if (msg.message == WM_KEYDOWN) {
			if (msg.wParam == VK_ESCAPE) {
				PostMessage(g_hGUI, WM_CLOSE, 0, 0);
				continue;
			}
			if (GetKeyState(VK_CONTROL) & 0x8000) {
				if (msg.wParam == 'S' || msg.wParam == 's') {
					PostMessage(g_hGUI, WM_COMMAND, IDC_BTN_SAVE, 0);
					continue;
				}
				if (msg.wParam == 'R' || msg.wParam == 'r') {
					PostMessage(g_hGUI, WM_COMMAND, IDC_BTN_RELOAD, 0);
					continue;
				}
			}
		}
		if (IsDialogMessageA(g_hGUI, &msg)) {
			continue;
		}
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}

	if (hParent && IsWindow(hParent)) {
		EnableWindow(hParent, TRUE);
	}
	os_internal_window_dialog_end();

	if (g_hFont && g_hFont != (HFONT)GetStockObject(DEFAULT_GUI_FONT)) {
		DeleteObject(g_hFont);
		g_hFont = NULL;
	}

	return g_bModifiedSaved;
}
