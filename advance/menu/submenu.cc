/*
 * This file is part of the Advance project.
 *
 * Copyright (C) 1999, 2000, 2001, 2002, 2003 Andrea Mazzoleni
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details. 
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#include "portable.h"
#include "menu.h"
#include "submenu.h"
#include "scraper.h"
#include "editor.h"
#include "text.h"
#include "play.h"
#include "color.h"
#include "event.h"
#include "advance.h"
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cctype>
#include <windows.h>
#include <string>  
#include <iostream> 
#include <fstream> 
#include <vector>
#include <set>
#include <iostream>
#include <string>
#include <fstream>

using namespace std;
extern vector<string> ListaEmuladores;
extern bool NumerarLista;
int ItemSelecionado=0;
bool theme_reload_pending = false;   // NOVO: ver submenu.h

#define MSG_CHOICE_DX 30*int_font_dx_get()
#define MSG_CHOICE_X (int_dx_get()-MSG_CHOICE_DX)/2
#define MSG_CHOICE_Y int_dy_get()/2

string menu_name(config_state& rs, const string& s, unsigned event)
{
	if (!rs.menu_key)
		return s;
	string name = event_name(event);
	if (!name.length())
		return s;
	return s + "^" + name;
}

#define SORT_CHOICE_DX 40*int_font_dx_get()

int run_sort(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("NOME (PADRAO)", sort_by_name));
	ch.insert(ch.end(), choice("PARENTE", sort_by_root_name));
	ch.insert(ch.end(), choice("EMULADOR", sort_by_emulator));
	ch.insert(ch.end(), choice("TEMPO JOGADO", sort_by_time));
	ch.insert(ch.end(), choice("VEZES JOGADO", sort_by_session));
	ch.insert(ch.end(), choice("TEMPO JOGANDO", sort_by_timepersession));
	ch.insert(ch.end(), choice("TIPO", sort_by_type));
	ch.insert(ch.end(), choice("FABRICANTE", sort_by_manufacturer));
	ch.insert(ch.end(), choice("ANO", sort_by_year));
	ch.insert(ch.end(), choice("TAMANHO", sort_by_size));
	ch.insert(ch.end(), choice("RESOLUCAO", sort_by_res));
	ch.insert(ch.end(), choice("INFOMACAO", sort_by_info));
	choice_bag::iterator i = ch.find_by_value(rs.sort_get());
	if (i == ch.end())
		i = ch.begin();
	int key = ch.run(" SELECIONE O MODO DE ORDENAR", THIRD_CHOICE_X, THIRD_CHOICE_Y, SORT_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.sort_set((listsort_t)i->value_get());
	}
	return key;
}

#define REBOOT_CHOICE_DX 45*int_font_dx_get()

int run_reboot(config_state& rs)
{
	choice_bag ch;
		ch.insert(ch.end(), choice("REINICIAR O PROGRAMA",false, 1));
		ch.insert(ch.end(), choice("REINICIAR MAQUINA COMPLETA",false, 2));
		ch.insert(ch.end(), choice("DESLIGAR A MAQUINA",false, 3));
	choice_bag::iterator i = ch.begin();
	string sp;
	int key = ch.run(" REINICIALIZACAO/DESLIGAMENTO", SECOND_CHOICE_X + 240, SECOND_CHOICE_Y, REBOOT_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		if (i->value_get()>=-1 && i->value_get()<=256) {
			switch (i->value_get()) {
			case 1 : 
				advmenu_restart_countdown(
					"REINICIAR ADVANCEMENU",
					"Reinicializacao solicitada pelo usuario.",
					"Reiniciando o AdvanceMENU...",
					5
				);
				return EVENT_ESC_FORCE;
			case 2 :
				ShellExecute(0, "open", "cmd.exe", "/c shutdown /r /t 0", 0, SW_HIDE);
				break;
			case 3 :
				ShellExecute(0, "open", "cmd.exe", "/c shutdown /p", 0, SW_HIDE);
				break;
			default:
				break;
			}
		} 
		if (advmenu_restart_requested()) return EVENT_ESC_FORCE;
		return true;
	} 
	if (advmenu_restart_requested()) return EVENT_ESC_FORCE;
	return false;
}

#define REMOVEMULE_CHOICE_DX 45*int_font_dx_get()

int remover_emu(config_state& rs)
{
	choice_bag ch;
	bool done = false;
	for (size_t i = 0; i < ListaEmuladores.size(); ++i) {
		if (emulator_removed_is(ListaEmuladores[i])) {
			if (ItemSelecionado == i) {
				ch.insert(ch.end(), choice(" - " + ListaEmuladores[i] + " (REMOVIDO)", true, i));
			} else {
				ch.insert(ch.end(), choice(" - " + ListaEmuladores[i] + " (REMOVIDO)", false, i));
			}
		} else {
			if (ItemSelecionado == i) {
				ch.insert(ch.end(), choice(" + " + ListaEmuladores[i], true, i));
			} else {
				ch.insert(ch.end(), choice(" + " + ListaEmuladores[i], false, i));
			}
		}
	}
	choice_bag::iterator i = ch.begin();
	do {
	void* save = int_save();
	int key = ch.run(" REMOVER EMULADOR (NECESSITA REINICIALIZACAO)", SECOND_CHOICE_X+240, SECOND_CHOICE_Y, REMOVEMULE_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		if (i->value_get() >= 0 && i->value_get() < (int)ListaEmuladores.size()) {
			string emu_sel = ListaEmuladores[i->value_get()];
			bool is_rem = emulator_removed_is(emu_sel);
			emulator_removed_set(emu_sel, !is_rem);
			ItemSelecionado = i->value_get();
			done = true;
		}
	}
		if (key == EVENT_ESC || key == EVENT_ESCEMULE ) {
			done =true;
			return true;
		}
		int_restore(save);
	} while (!done);
	return false;
}

#define TEMA_CHOICE_DX 40*int_font_dx_get()

// =============================================================================
// Lista automaticamente os temas instalados em .\Layouts\<PASTA>.
// A diretiva theme_name_exibition no advmenu.rc serve para traduzir o nome:
// NOME_DA_PASTA = Nome a exibir
// =============================================================================
struct theme_folder_entry {
	string folder;
	string display_name;
};

static inline bool str_case_less(const string& a, const string& b)
{
	size_t min_len = (a.length() < b.length()) ? a.length() : b.length();
	for (size_t i = 0; i < min_len; ++i) {
		unsigned char ca = (unsigned char)tolower((unsigned char)a[i]);
		unsigned char cb = (unsigned char)tolower((unsigned char)b[i]);
		if (ca != cb)
			return ca < cb;
	}
	return a.length() < b.length();
}

static inline bool str_case_equals(const string& a, const string& b)
{
	if (a.length() != b.length())
		return false;
	for (size_t i = 0; i < a.length(); ++i) {
		if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
			return false;
	}
	return true;
}

string get_system_theme_folder(const config_state& rs)
{
	return clean_folder_path(rs.system_theme_folder, ".\\Layouts");
}

string get_system_backgrounds_folder(const config_state& rs)
{
	return clean_folder_path(rs.system_backgrounds_folder, ".\\Artes\\MENU\\titles");
}

string get_system_marquees_folder(const config_state& rs)
{
	return clean_folder_path(rs.system_marquees_folder, ".\\Artes\\MENU\\marquees");
}

static bool theme_folder_entry_less(const theme_folder_entry& a, const theme_folder_entry& b)
{
	return str_case_less(a.folder, b.folder);
}

static bool theme_folder_has_amp(const string& theme_root, const string& folder)
{
	string pattern = theme_root + "\\" + folder + "\\*.amp";
	WIN32_FIND_DATAA data;
	HANDLE find = FindFirstFileA(pattern.c_str(), &data);
	if (find == INVALID_HANDLE_VALUE)
		return false;

	bool found = false;
	do {
		if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
			found = true;
			break;
		}
	} while (FindNextFileA(find, &data));

	FindClose(find);
	return found;
}

static string theme_display_name(const string& folder)
{
	string ex = theme_name_exibition_get(folder);
	if (!ex.empty())
		return ex;

	string result = folder;
	for (size_t i = 0; i < result.size(); ++i) {
		if (result[i] == '_')
			result[i] = ' ';
	}
	return result;
}

static vector<theme_folder_entry> theme_folder_list(const string& theme_root)
{
	vector<theme_folder_entry> themes;
	WIN32_FIND_DATAA data;
	string pattern = theme_root + "\\*";
	HANDLE find = FindFirstFileA(pattern.c_str(), &data);
	if (find == INVALID_HANDLE_VALUE)
		return themes;

	do {
		if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			continue;

		string folder = data.cFileName;
		if (folder == "." || folder == "..")
			continue;

		// Uma pasta so aparece no seletor se tiver arquivos .amp de tema.
		if (!theme_folder_has_amp(theme_root, folder))
			continue;

		theme_folder_entry entry;
		entry.folder = folder;
		entry.display_name = theme_display_name(folder);
		themes.push_back(entry);
	} while (FindNextFileA(find, &data));

	FindClose(find);
	sort(themes.begin(), themes.end(), theme_folder_entry_less);
	return themes;
}

int run_selectheme(config_state& rs)
{
	choice_bag ch;
	string theme_root = get_system_theme_folder(rs);
	vector<theme_folder_entry> themes = theme_folder_list(theme_root);
	if (themes.empty())
		return true;

	string selected_value = rs.system_theme_selected;

	for (size_t index = 0; index < themes.size(); ++index) {
		bool selected = (selected_value == themes[index].folder);
		string label = (selected ? ">>" : "") + themes[index].display_name;
		ch.insert(ch.end(), choice(label, selected, (int)index + 1));
	}

	choice_bag::iterator selected_choice = ch.begin();
	for (choice_bag::iterator it = ch.begin(); it != ch.end(); ++it) {
		int value = it->value_get();
		if (value > 0 && (size_t)value <= themes.size()) {
			if (selected_value == themes[(size_t)value - 1].folder) {
				selected_choice = it;
				break;
			}
		}
	}

	int key = ch.run("TEMAS", SECOND_CHOICE_X + 240, SECOND_CHOICE_Y, TEMA_CHOICE_DX, selected_choice);
	if (key == EVENT_ENTER) {
		int value = selected_choice->value_get();
		if (value > 0 && (size_t)value <= themes.size()) {
			const theme_folder_entry& selected_theme = themes[(size_t)value - 1];
			string folder_path = theme_root + "\\" + selected_theme.folder;
			run_settema(rs, folder_path, theme_root);
			rs.system_theme_selected = selected_theme.folder;
			extern adv_conf* g_config_context;
			system_setting_set(g_config_context, "system_theme_selected", selected_theme.folder);
		}
		return true;
	}
	return false;
}

// =============================================================================
// run_settema
//
// Copia os .amp do tema escolhido para a pasta de temas configurada e recarrega
// os layouts SEM reiniciar o advmenu.
// =============================================================================
int run_settema(config_state& rs, const std::string& sr, const std::string& target_theme_root)
{
	string target_root = target_theme_root.empty() ? get_system_theme_folder(rs) : target_theme_root;
	CreateDirectoryA(target_root.c_str(), NULL);
	string p;
	for (size_t i = 0; i < ListaEmuladores.size(); ++i) {
		p = ListaEmuladores[i];
		string fileExist = sr + "\\" + p + ".amp";
		DWORD attr = GetFileAttributesA(fileExist.c_str());
		string srcFile = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY))
			? fileExist : (sr + "\\skin.amp");
		string dstFile = target_root + "\\" + p + ".amp";
		CopyFileA(srcFile.c_str(), dstFile.c_str(), FALSE);
	}

	{
		p = "MENU_SYSTEMS";
		string fileExist = sr + "\\" + p + ".amp";
		DWORD attr = GetFileAttributesA(fileExist.c_str());
		string srcFile = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY))
			? fileExist : (sr + "\\skin.amp");
		string dstFile = target_root + "\\" + p + ".amp";
		CopyFileA(srcFile.c_str(), dstFile.c_str(), FALSE);
	}

	if (rs.menu_systems) {
		rs.menu_systems->custom_file_path_set(target_root + "\\MENU_SYSTEMS.amp");
	}
	for (pemulator_container::iterator j = rs.emu.begin(); j != rs.emu.end(); ++j) {
		(*j)->custom_file_path_set(target_root + "\\" + (*j)->user_name_get() + ".amp");
	}

	for (playout_container::iterator it = rs.lay_cont.begin(); it != rs.lay_cont.end(); ++it)
		delete *it;
	rs.lay_cont.clear();

	layouts_load(rs);
	rs.restore_save();
	// NOVO: o menu e' reconstruido do zero. Sem isto, o retorno do submenu
	// era tratado como "silencioso" (silent = true) e os clipes/som de
	// previa so comecavam depois de rolar um item da lista.
	theme_reload_pending = true;
	// NOVO: o primeiro quadro de um menu de layout recem-construido sai
	// incompleto; quem completa e' a segunda passada de run_menu_layout (a que
	// roda na abertura do programa e na troca de emulador, via
	// LoopCheck/EmuladorSalvo). A troca de tema reconstroi o menu mas nao
	// passava por ela, e o tema so aparecia por completo depois de mover um item
	// da lista. Zerar LoopCheck aciona essa passada extra.
	LoopCheck = false;

	return false;
}

// =============================================================================
// NOVO: Trocar Resolucao de Tela (grava no .rc + reinicia o advmenu)
// =============================================================================
#define RESOLUTION_CHOICE_DX 30*int_font_dx_get()

static string resolution_trim(const string& s)
{
	size_t start = 0;
	while (start < s.length() && isspace((unsigned char)s[start])) ++start;
	size_t end = s.length();
	while (end > start && isspace((unsigned char)s[end-1])) --end;
	return s.substr(start, end - start);
}

struct resolution_entry {
	size_t line_no;
	int    w;
	int    h;
	bool   is_comment;
};

static bool run_setresolution(config_state& rs, int target_w, int target_h)
{
	string rc_file = file_config_file_home("advmenu.rc");

	ifstream in(rc_file.c_str(), ios::in | ios::binary);
	if (!in.good())
		return false;

	vector<string> lines;
	string line;
	while (getline(in, line)) {
		if (!line.empty() && line[line.length()-1] == '\r')
			line.erase(line.length()-1);
		lines.push_back(line);
	}
	in.close();

	vector<resolution_entry> entries;
	for (size_t i = 0; i < lines.size(); ++i) {
		string t = resolution_trim(lines[i]);
		bool is_comment = false;
		if (!t.empty() && t[0] == '#') {
			is_comment = true;
			t = resolution_trim(t.substr(1));
		}
		if (t.compare(0, 13, "display_size ") == 0 || t == "display_size") {
			int w = 0, h = 0;
			int n = sscanf(t.c_str(), "display_size %d %d", &w, &h);
			if (n == 1) h = w * 3 / 4;
			if (n == 2 && w > 0 && h > 0) {
				resolution_entry e;
				e.line_no = i;
				e.w = w;
				e.h = h;
				e.is_comment = is_comment;
				entries.push_back(e);
			}
		}
	}

	vector<size_t> active_indices;
	vector<size_t> comment_indices;
	for (size_t i = 0; i < entries.size(); ++i) {
		if (entries[i].is_comment)
			comment_indices.push_back(i);
		else
			active_indices.push_back(i);
	}

	bool active_in_template = false;
	for (size_t a = 0; a < active_indices.size(); ++a) {
		for (size_t c = 0; c < comment_indices.size(); ++c) {
			if (entries[active_indices[a]].w == entries[comment_indices[c]].w &&
			    entries[active_indices[a]].h == entries[comment_indices[c]].h) {
				active_in_template = true;
				break;
			}
		}
		if (active_in_template) break;
	}

	bool modified = false;
	if (active_in_template && !active_indices.empty()) {
		// Estrutura A: ha uma linha ativa separada da lista de opcoes comentadas (template).
		// Atualiza a primeira linha ativa sem mexer nas linhas comentadas, preservando a ordem intacta.
		size_t primary_active_line = entries[active_indices[0]].line_no;
		ostringstream os;
		os << "display_size " << target_w << " " << target_h;
		lines[primary_active_line] = os.str();
		modified = true;

		// Se existirem outras linhas ativas excedentes, comenta-as
		for (size_t a = 1; a < active_indices.size(); ++a) {
			size_t extra_line = entries[active_indices[a]].line_no;
			string t = resolution_trim(lines[extra_line]);
			if (!t.empty() && t[0] != '#') {
				lines[extra_line] = "#" + lines[extra_line];
			}
		}
	} else if (!entries.empty()) {
		// Estrutura B: as resolucoes estao listadas e uma delas e descomentada.
		bool found_target = false;
		for (size_t i = 0; i < entries.size(); ++i) {
			if (entries[i].w == target_w && entries[i].h == target_h) {
				ostringstream os;
				os << "display_size " << target_w << " " << target_h;
				lines[entries[i].line_no] = os.str();
				found_target = true;
			} else if (!entries[i].is_comment) {
				ostringstream os;
				os << "#display_size " << entries[i].w << " " << entries[i].h;
				lines[entries[i].line_no] = os.str();
			}
		}
		if (!found_target) {
			ostringstream os;
			os << "display_size " << target_w << " " << target_h;
			lines.push_back(os.str());
		}
		modified = true;
	} else {
		ostringstream os;
		os << "display_size " << target_w << " " << target_h;
		lines.push_back(os.str());
		modified = true;
	}

	if (modified) {
		ofstream out(rc_file.c_str(), ios::out | ios::binary);
		if (!out.good())
			return false;
		for (size_t i = 0; i < lines.size(); ++i)
			out << lines[i] << "\r\n";
		out.close();
	}

	// Atualiza e recarrega no g_config_context para a persistencia correta na saida limpa
	extern adv_conf* g_config_context;
	if (g_config_context) {
		ostringstream os;
		os << target_w << " " << target_h;
		conf_string_set(g_config_context, "", "display_size", os.str().c_str());
	}

	// Atualiza a resolucao na estrutura rs ativa
	rs.video_sizex = target_w;
	rs.video_sizey = target_h;

	return true;
}

static bool g_advmenu_restart_requested = false;
static bool g_advmenu_is_restart = false;

bool advmenu_restart_requested()
{
	return g_advmenu_restart_requested;
}

bool advmenu_is_restart()
{
	return g_advmenu_is_restart;
}

void advmenu_set_is_restart(bool val)
{
	g_advmenu_is_restart = val;
}

void run_restart_advmenu()
{
	g_advmenu_restart_requested = true;
	event_push(EVENT_ESC_FORCE);
}

void advmenu_restart_execute()
{
	char exe_path[MAX_PATH];
	if (GetModuleFileNameA(NULL, exe_path, MAX_PATH) == 0)
		return;

	string dir;
	char* last_slash = strrchr(exe_path, '\\');
	if (!last_slash) last_slash = strrchr(exe_path, '/');
	if (last_slash) {
		dir = string(exe_path, last_slash - exe_path);
	}

	// Cria arquivo marcador de restart para que a nova instancia saiba que e um reinicio
	// e suprima a intro (alem de passar o parametro -restart)
	string flag_path = dir.empty() ? ".advmenu_restarting" : (dir + "\\.advmenu_restarting");
	HANDLE hf = CreateFileA(flag_path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hf != INVALID_HANDLE_VALUE) {
		CloseHandle(hf);
	}

	// Sem espera artificial (ping): a limpeza do processo atual (arquivos, video e
	// som) ja terminou antes desta funcao ser chamada. O JoyToKey e encerrado de
	// forma sincrona aqui, antes de abrir a nova instancia, para evitar que o
	// taskkill do processo antigo mate o JoyToKey relancado pelo novo processo.
	string cmd = "/c taskkill /f /im JoyToKey.exe >nul 2>&1 & ";
	if (!dir.empty()) {
		cmd += "cd /d \"" + dir + "\" && ";
	}
	cmd += "start \"\" \"" + string(exe_path) + "\" -restart";
	ShellExecuteA(0, "open", "cmd.exe", cmd.c_str(), dir.empty() ? 0 : dir.c_str(), SW_HIDE);
}

static void draw_restart_box(const string& title, const string& message, const string& subtext, int countdown)
{
	int border = int_font_dx_get() / 2;
	int fdy = int_font_dy_get();
	int box_w = int_dx_get() * 70 / 100;
	if (box_w < 480 && int_dx_get() >= 480) box_w = 480;
	int box_h = fdy * 9 + border * 4;
	int box_x = (int_dx_get() - box_w) / 2;
	int box_y = (int_dy_get() - box_h) / 2;

	int_box(box_x, box_y, box_w, box_h, 2, COLOR_CHOICE_TITLE.foreground);
	int_clear(box_x + 2, box_y + 2, box_w - 4, box_h - 4, COLOR_CHOICE_NORMAL.background);

	int_put_filled(box_x + border, box_y + border, box_w - 2 * border, " " + title, COLOR_CHOICE_TITLE);

	int_put(box_x + border, box_y + border + fdy * 2, box_w - 2 * border, message, COLOR_CHOICE_NORMAL);
	int_put(box_x + border, box_y + border + fdy * 4, box_w - 2 * border, subtext, COLOR_CHOICE_SELECT);

	string footer;
	if (countdown > 0) {
		ostringstream os;
		os << "Reiniciando em " << countdown << "s...";
		footer = os.str();
	} else {
		footer = "Reiniciando o AdvanceMENU agora...";
	}
	int_put_filled(box_x + border, box_y + box_h - border - fdy, box_w - 2 * border, footer, COLOR_CHOICE_TITLE);

	int_update(false);
}

static void remover_wait_release_and_clear()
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

void advmenu_restart_countdown(const string& title, const string& message, const string& subtext, int seconds)
{
	if (seconds <= 0) {
		seconds = 5;
	}

	// Aguarda somente a liberacao fisica da tecla usada no menu (ENTER/ESC), para
	// o novo processo nao receber o comando duas vezes.
	remover_wait_release_and_clear();

	DWORD start_ticks = GetTickCount();
	int last_sec = -1;

	while (true) {
		DWORD elapsed = GetTickCount() - start_ticks;
		int remaining = seconds - (int)(elapsed / 1000);
		if (remaining <= 0) {
			break;
		}

		if (remaining != last_sec) {
			last_sec = remaining;
			draw_restart_box(title, message, subtext, remaining);
			int_idle_time_reset();
		}

		MSG msg;
		while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
		play_poll();
		keyb_poll();
		joystickb_poll();
		event_poll();
		event_clear();

		Sleep(50);
	}

	// Desenha e descarrega o quadro final uma unica vez.
	draw_restart_box(title, message, subtext, 0);
	int_idle_time_reset();

	MSG msg;
	while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	play_poll();
	keyb_poll();
	joystickb_poll();
	event_poll();
	event_clear();

	run_restart_advmenu();
}

static void remover_emu_countdown_restart()
{
	advmenu_restart_countdown(
		"REMOVER EMULADORES",
		"Alteracoes detectadas na lista de emuladores.",
		"Reiniciando para carregar a nova lista de emuladores...",
		5
	);
}

// =============================================================================
// NOVO: Mudar Ordem dos Emuladores (SYSTEMS.xml)
// =============================================================================
static string systems_get_xml_dir(const config_state& rs)
{
	string dir = rs.xml_dir;
	size_t start = 0;
	while (start < dir.length() && (unsigned char)dir[start] <= ' ') ++start;
	size_t end = dir.length();
	while (end > start && (unsigned char)dir[end - 1] <= ' ') --end;
	dir = dir.substr(start, end - start);

	if (dir.empty() || dir == "default") {
		if (GetFileAttributesA(".\\Listas") != INVALID_FILE_ATTRIBUTES) {
			dir = ".\\Listas";
		} else if (GetFileAttributesA("Listas") != INVALID_FILE_ATTRIBUTES) {
			dir = "Listas";
		} else if (GetFileAttributesA("..\\Listas") != INVALID_FILE_ATTRIBUTES) {
			dir = "..\\Listas";
		} else {
			dir = ".\\Listas";
		}
	}
	for (size_t i = 0; i < dir.length(); ++i) {
		if (dir[i] == '/') dir[i] = '\\';
	}
	while (!dir.empty() && (dir[dir.length() - 1] == '\\')) {
		dir.erase(dir.length() - 1);
	}
	return dir;
}

int run_mudar_ordem_emuladores(config_state& rs)
{
	string xml_dir = systems_get_xml_dir(rs);
	string xml_file = xml_dir + "\\SYSTEMS.xml";
	if (GetFileAttributesA(xml_file.c_str()) == INVALID_FILE_ATTRIBUTES) {
		string lower = xml_dir + "\\systems.xml";
		if (GetFileAttributesA(lower.c_str()) != INVALID_FILE_ATTRIBUTES) {
			xml_file = lower;
		}
	}

	FILETIME ft_before;
	ZeroMemory(&ft_before, sizeof(ft_before));
	bool had_file = false;
	HANDLE hf = CreateFileA(xml_file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	if (hf != INVALID_HANDLE_VALUE) {
		GetFileTime(hf, NULL, NULL, &ft_before);
		CloseHandle(hf);
		had_file = true;
	}

	// Executa a janela do editor diretamente de dentro do código do AdvMenu
	bool saved = run_systems_editor(xml_dir, ListaEmuladores);

	bool changed = false;
	hf = CreateFileA(xml_file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	if (hf != INVALID_HANDLE_VALUE) {
		FILETIME ft_after;
		GetFileTime(hf, NULL, NULL, &ft_after);
		CloseHandle(hf);
		if (!had_file || CompareFileTime(&ft_before, &ft_after) != 0) {
			changed = true;
		}
	}
	if (saved) changed = true;

	event_clear();

	if (changed) {
		advmenu_restart_countdown(
			"MUDAR ORDEM DOS EMULADORES",
			"Ordem dos emuladores salva com sucesso!",
			"Reiniciando para carregar a nova configuracao...",
			5
		);
		return true;
	}

	return false;
}

int run_selectresolution(config_state& rs)
{
	string rc_file = file_config_file_home("advmenu.rc");

	vector<pair<int,int> > resolutions;
	vector<pair<int,int> > file_commented;
	vector<pair<int,int> > file_active;
	vector<pair<int,int> > file_all;

	ifstream in(rc_file.c_str());
	if (in.good()) {
		string line;
		while (getline(in, line)) {
			string t = resolution_trim(line);
			bool is_comment = false;
			if (!t.empty() && t[0] == '#') {
				is_comment = true;
				t = resolution_trim(t.substr(1));
			}
			if (t.compare(0, 13, "display_size ") == 0 || t == "display_size") {
				int w = 0, h = 0;
				int n = sscanf(t.c_str(), "display_size %d %d", &w, &h);
				if (n == 1) h = w * 3 / 4;
				if (n == 2 && w > 0 && h > 0) {
					pair<int,int> res = make_pair(w, h);
					bool in_all = false;
					for (size_t j = 0; j < file_all.size(); ++j) {
						if (file_all[j] == res) { in_all = true; break; }
					}
					if (!in_all) file_all.push_back(res);

					if (is_comment) {
						bool in_comm = false;
						for (size_t j = 0; j < file_commented.size(); ++j) {
							if (file_commented[j] == res) { in_comm = true; break; }
						}
						if (!in_comm) file_commented.push_back(res);
					} else {
						bool in_act = false;
						for (size_t j = 0; j < file_active.size(); ++j) {
							if (file_active[j] == res) { in_act = true; break; }
						}
						if (!in_act) file_active.push_back(res);
					}
				}
			}
		}
	}
	in.close();

	// Verifica se ha sobreposicao (active duplicando resolucao comentada, estilo template)
	bool has_overlap = false;
	for (size_t a = 0; a < file_active.size(); ++a) {
		for (size_t c = 0; c < file_commented.size(); ++c) {
			if (file_active[a] == file_commented[c]) {
				has_overlap = true;
				break;
			}
		}
		if (has_overlap) break;
	}

	if (has_overlap && !file_commented.empty()) {
		// O bloco de resolucoes comentadas define a ordem e lista do usuario no .rc
		resolutions = file_commented;
		for (size_t a = 0; a < file_active.size(); ++a) {
			bool found = false;
			for (size_t r = 0; r < resolutions.size(); ++r) {
				if (resolutions[r] == file_active[a]) { found = true; break; }
			}
			if (!found) resolutions.push_back(file_active[a]);
		}
	} else if (!file_all.empty()) {
		// Todas as resolucoes do arquivo na ordem exata definida no .rc
		resolutions = file_all;
	} else {
		// Fallback apenas se nao houver nenhuma resolucao configurada no advmenu.rc
		resolutions.push_back(make_pair(800, 600));
		resolutions.push_back(make_pair(1024, 768));
		resolutions.push_back(make_pair(1280, 720));
		resolutions.push_back(make_pair(1280, 800));
		resolutions.push_back(make_pair(1366, 768));
		resolutions.push_back(make_pair(1440, 900));
		resolutions.push_back(make_pair(1600, 900));
		resolutions.push_back(make_pair(1920, 1080));
	}

	choice_bag ch;
	int current_index = -1;
	for (size_t i = 0; i < resolutions.size(); ++i) {
		ostringstream os;
		os << resolutions[i].first << " x " << resolutions[i].second;
		if (resolutions[i].first == rs.video_sizex && resolutions[i].second == rs.video_sizey) {
			os << "   >>";
			current_index = (int)i;
		}
		ch.insert(ch.end(), choice(os.str(), (int)i));
	}

	choice_bag::iterator i = ch.begin();
	if (current_index >= 0)
		i = ch.begin() + current_index;

	int key = ch.run(" TROCAR RESOLUCAO DE TELA",
	                 SECOND_CHOICE_X + 240, SECOND_CHOICE_Y,
	                 RESOLUTION_CHOICE_DX, i);

	if (key == EVENT_ENTER) {
		int idx = i->value_get();
		if (idx >= 0 && idx < (int)resolutions.size()) {
			run_setresolution(rs, resolutions[idx].first, resolutions[idx].second);
			ostringstream os_res;
			os_res << resolutions[idx].first << " x " << resolutions[idx].second;
			advmenu_restart_countdown(
				"RESOLUCAO DE TELA",
				"Nova resolucao definida: " + os_res.str(),
				"Reiniciando para aplicar a nova resolucao...",
				5
			);
			return EVENT_ESC_FORCE;
		}
		return EVENT_ENTER;
	}
	return EVENT_NONE;
}

// =============================================================================
// NOVO: Alternar tela cheia / janela (grava no .rc + reinicia o advmenu)
// =============================================================================
static bool run_is_fullscreen_active()
{
	extern adv_conf* g_config_context;
	if (g_config_context) {
		int val = conf_int_get_default(g_config_context, "device_video_output");
		if (val == adv_output_fullscreen)
			return true;
		if (val == adv_output_window)
			return false;
	}

	string rc_file = file_config_file_home("advmenu.rc");
	bool is_fullscreen = false;
	ifstream in(rc_file.c_str());
	if (in.good()) {
		string line;
		while (getline(in, line)) {
			string t = resolution_trim(line);
			if (t.empty() || t[0] == '#')
				continue;
			if (t.compare(0, 20, "device_video_output ") == 0 || t == "device_video_output") {
				string val = "";
				if (t.length() > 20) val = resolution_trim(t.substr(20));
				if (val == "fullscreen")
					is_fullscreen = true;
				else if (val == "window")
					is_fullscreen = false;
				else if (val == "auto")
					is_fullscreen = true;
			}
		}
	}
	in.close();
	return is_fullscreen;
}

static bool run_setfullscreen(config_state& rs, bool want_fullscreen)
{
	string rc_file = file_config_file_home("advmenu.rc");

	ifstream in(rc_file.c_str(), ios::in | ios::binary);
	if (!in.good())
		return false;

	vector<string> lines;
	string line;
	while (getline(in, line)) {
		if (!line.empty() && line[line.length()-1] == '\r')
			line.erase(line.length()-1);
		lines.push_back(line);
	}
	in.close();

	bool found = false;
	for (size_t i = 0; i < lines.size(); ++i) {
		string t = resolution_trim(lines[i]);
		if (!t.empty() && t[0] == '#')
			t = resolution_trim(t.substr(1));
		if (t.compare(0, 20, "device_video_output ") == 0 || t == "device_video_output") {
			if (!found) {
				if (want_fullscreen)
					lines[i] = "device_video_output fullscreen";
				else
					lines[i] = "device_video_output window";
				found = true;
			} else {
				if (want_fullscreen)
					lines[i] = "#device_video_output window";
				else
					lines[i] = "#device_video_output fullscreen";
			}
		}
	}

	if (!found) {
		if (want_fullscreen) {
			lines.push_back("device_video_output fullscreen");
			lines.push_back("#device_video_output window");
		} else {
			lines.push_back("#device_video_output fullscreen");
			lines.push_back("device_video_output window");
		}
	}

	ofstream out(rc_file.c_str(), ios::out | ios::binary);
	if (!out.good())
		return false;
	for (size_t i = 0; i < lines.size(); ++i)
		out << lines[i] << "\r\n";
	out.close();

	// Atualiza e recarrega no g_config_context para a persistencia correta na saida limpa
	extern adv_conf* g_config_context;
	if (g_config_context) {
		conf_int_set(g_config_context, "", "device_video_output", want_fullscreen ? adv_output_fullscreen : adv_output_window);
	}

	return true;
}

int run_switchvideomode(config_state& rs)
{
	bool is_fullscreen = run_is_fullscreen_active();
	run_setfullscreen(rs, !is_fullscreen);
	advmenu_restart_countdown(
		"MODO DE VIDEO",
		string("Alternando para ") + (!is_fullscreen ? "TELA CHEIA" : "MODO JANELA"),
		"Reiniciando para aplicar o novo modo de video...",
		5
	);
	return EVENT_ESC_FORCE;
}

// =============================================================================
// NOVO: Ativar / desativar bloqueio de desktop (misc_hidedesktop no .rc e no SO)
// =============================================================================
static bool run_is_hidedesktop_active()
{
	string rc_file = file_config_file_home("advmenu.rc");

	bool is_hidden = true; // default e' yes
	ifstream in(rc_file.c_str());
	if (in.good()) {
		string line;
		while (getline(in, line)) {
			string t = resolution_trim(line);
			if (t.empty() || t[0] == '#')
				continue;
			if (t.compare(0, 17, "misc_hidedesktop ") == 0) {
				string val = resolution_trim(t.substr(17));
				if (val == "yes")
					is_hidden = true;
				else if (val == "no")
					is_hidden = false;
			}
		}
	}
	in.close();
	return is_hidden;
}

static bool run_sethidedesktop(bool want_hide)
{
	string rc_file = file_config_file_home("advmenu.rc");

	ifstream in(rc_file.c_str(), ios::in | ios::binary);
	if (!in.good())
		return false;

	vector<string> lines;
	string line;
	while (getline(in, line)) {
		if (!line.empty() && line[line.length()-1] == '\r')
			line.erase(line.length()-1);
		lines.push_back(line);
	}
	in.close();

	bool found = false;
	for (size_t i = 0; i < lines.size(); ++i) {
		string t = resolution_trim(lines[i]);
		if (!t.empty() && t[0] == '#')
			t = resolution_trim(t.substr(1));
		if (t.compare(0, 17, "misc_hidedesktop ") == 0) {
			lines[i] = string("misc_hidedesktop ") + (want_hide ? "yes" : "no");
			found = true;
		}
	}

	if (!found) {
		lines.push_back(string("misc_hidedesktop ") + (want_hide ? "yes" : "no"));
	}

	ofstream out(rc_file.c_str(), ios::out | ios::binary);
	if (!out.good())
		return false;
	for (size_t i = 0; i < lines.size(); ++i)
		out << lines[i] << "\r\n";
	out.close();

	extern adv_conf* g_config_context;
	if (g_config_context) {
		conf_string_set(g_config_context, "", "misc_hidedesktop", want_hide ? "yes" : "no");
	}

	return true;
}

int run_togglehidedesktop(config_state& rs)
{
	bool is_active = run_is_hidedesktop_active();
	bool new_state = !is_active;

	// Salva o novo estado no advmenu.rc para permanecer salvo
	run_sethidedesktop(new_state);

	// Bloqueia imediatamente ou desbloqueia o desktop
	if (new_state) {
		os_desktop_hide();
	} else {
		os_desktop_show();
	}

	return EVENT_ENTER;
}

#define BACKGROUND_CHOICE_DX 40*int_font_dx_get()
#define MARQUEE_CHOICE_DX 40*int_font_dx_get()

// =============================================================================
// Seletor dinamico de backgrounds e marquees.
// Cada subpasta de titles/marquees que contenha arquivos PNG e listada
// automaticamente. A secao correspondente do INI serve apenas para traducao:
// NOME_DA_PASTA = Nome a exibir
// =============================================================================
struct art_folder_entry {
	string folder;
	string display_name;
};

static string art_lower(const string& value)
{
	string result = value;
	for (size_t i = 0; i < result.size(); ++i)
		result[i] = (char)tolower((unsigned char)result[i]);
	return result;
}

static bool art_folder_entry_less(const art_folder_entry& a, const art_folder_entry& b)
{
	return str_case_less(a.folder, b.folder);
}

static bool art_folder_has_png(const string& root, const string& folder)
{
	string pattern = root + "\\" + folder + "\\*.png";
	WIN32_FIND_DATAA data;
	HANDLE find = FindFirstFileA(pattern.c_str(), &data);
	if (find == INVALID_HANDLE_VALUE)
		return false;

	bool found = false;
	do {
		if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
			found = true;
			break;
		}
	} while (FindNextFileA(find, &data));

	FindClose(find);
	return found;
}

static string art_display_name(const string& folder, const string& section)
{
	string ex;
	if (section == "BACKGROUNDS_NOMES") {
		ex = background_name_exibition_get(folder);
	} else if (section == "MARQUEES_NOMES") {
		ex = marquee_name_exibition_get(folder);
	}
	if (!ex.empty())
		return ex;

	string result = folder;
	for (size_t i = 0; i < result.size(); ++i) {
		if (result[i] == '_')
			result[i] = ' ';
	}
	return result;
}

static vector<art_folder_entry> art_folder_list(const string& root, const string& section)
{
	vector<art_folder_entry> entries;
	string pattern = root + "\\*";
	WIN32_FIND_DATAA data;
	HANDLE find = FindFirstFileA(pattern.c_str(), &data);
	if (find == INVALID_HANDLE_VALUE)
		return entries;

	do {
		if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			continue;

		string folder = data.cFileName;
		if (folder == "." || folder == "..")
			continue;
		if (!art_folder_has_png(root, folder))
			continue;

		art_folder_entry entry;
		entry.folder = folder;
		entry.display_name = art_display_name(folder, section);
		entries.push_back(entry);
	} while (FindNextFileA(find, &data));

	FindClose(find);
	sort(entries.begin(), entries.end(), art_folder_entry_less);
	return entries;
}

typedef int (*art_set_function)(config_state&, const std::string&);

static int run_select_art_folder(config_state& rs,
	const string& root, const string& translation_section,
	const string& config_tag, const string& window_title,
	art_set_function set_function, int choice_dx)
{
	vector<art_folder_entry> entries = art_folder_list(root, translation_section);
	if (entries.empty())
		return true;

	string selected_value;
	if (config_tag == "system_background_selected") {
		selected_value = rs.system_background_selected;
	} else if (config_tag == "system_marquee_selected") {
		selected_value = rs.system_marquee_selected;
	}

	choice_bag ch;
	for (size_t index = 0; index < entries.size(); ++index) {
		bool selected = str_case_equals(selected_value, entries[index].folder);
		string label = (selected ? ">>" : "") + entries[index].display_name;
		ch.insert(ch.end(), choice(label, selected, (int)index + 1));
	}

	choice_bag::iterator selected_choice = ch.begin();
	for (choice_bag::iterator it = ch.begin(); it != ch.end(); ++it) {
		int value = it->value_get();
		if (value > 0 && (size_t)value <= entries.size()) {
			bool selected = str_case_equals(selected_value, entries[(size_t)value - 1].folder);
			if (selected) {
				selected_choice = it;
				break;
			}
		}
	}

	int key = ch.run(window_title, SECOND_CHOICE_X + 240, SECOND_CHOICE_Y, choice_dx, selected_choice);
	if (key == EVENT_ENTER) {
		int value = selected_choice->value_get();
		if (value > 0 && (size_t)value <= entries.size()) {
			const art_folder_entry& selected_entry = entries[(size_t)value - 1];
			string selected_path = root + "\\" + selected_entry.folder;
			set_function(rs, selected_path);
			if (config_tag == "system_background_selected") {
				rs.system_background_selected = selected_entry.folder;
			} else if (config_tag == "system_marquee_selected") {
				rs.system_marquee_selected = selected_entry.folder;
			}
			extern adv_conf* g_config_context;
			system_setting_set(g_config_context, config_tag, selected_entry.folder);
		}
		return true;
	}
	return false;
}

static void art_apply_folder(config_state& rs, const string& source_root, const string& target_root)
{
	CreateDirectoryA(target_root.c_str(), NULL);

	// 1. Copia todos os .png de source_root para target_root de forma sincrona com CopyFileA nativo (instantaneo)
	set<string> copied_files;
	string pattern = source_root + "\\*.png";
	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
				string fname = fd.cFileName;
				string src = source_root + "\\" + fname;
				string dst = target_root + "\\" + fname;
				CopyFileA(src.c_str(), dst.c_str(), FALSE);
				copied_files.insert(art_lower(fname));
			}
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}

	// 2. Remove da raiz de target_root apenas os arquivos .png que nao pertencem ao novo conjunto
	pattern = target_root + "\\*.png";
	hFind = FindFirstFileA(pattern.c_str(), &fd);
	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
				string fname = fd.cFileName;
				if (copied_files.find(art_lower(fname)) == copied_files.end()) {
					string fpath = target_root + "\\" + fname;
					DeleteFileA(fpath.c_str());
				}
			}
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}
}

int run_setbackground(config_state& rs, const std::string& sr)
{
	string target_root = get_system_backgrounds_folder(rs);
	art_apply_folder(rs, sr, target_root);

	if (rs.menu_systems) {
		rs.menu_systems->user_title_path_set(target_root);
	}

	// Reseta os recursos de titulos na memoria para reatrelar aos novos arquivos imediatamente
	for (game_set::iterator it = rs.gar.begin(); it != rs.gar.end(); ++it) {
		it->preview_title_set(resource());
	}
	if (rs.menu_systems) {
		rs.menu_systems->preview_set(rs.gar);
	}
	for (pemulator_container::iterator i = rs.emu_active.begin(); i != rs.emu_active.end(); ++i) {
		(*i)->preview_set(rs.gar);
	}

	rs.restore_save();
	theme_reload_pending = true;
	LoopCheck = false;
	return false;
}

int run_setmarquee(config_state& rs, const std::string& sr)
{
	string target_root = get_system_marquees_folder(rs);
	art_apply_folder(rs, sr, target_root);

	if (rs.menu_systems) {
		rs.menu_systems->user_marquee_path_set(target_root);
	}

	// Reseta os recursos de marquees na memoria para reatrelar aos novos arquivos imediatamente
	for (game_set::iterator it = rs.gar.begin(); it != rs.gar.end(); ++it) {
		it->preview_marquee_set(resource());
	}
	if (rs.menu_systems) {
		rs.menu_systems->preview_set(rs.gar);
	}
	for (pemulator_container::iterator i = rs.emu_active.begin(); i != rs.emu_active.end(); ++i) {
		(*i)->preview_set(rs.gar);
	}

	rs.restore_save();
	theme_reload_pending = true;
	LoopCheck = false;
	return false;
}

int run_selecbackground(config_state& rs)
{
	string root = get_system_backgrounds_folder(rs);
	return run_select_art_folder(rs, root, "BACKGROUNDS_NOMES",
		"system_background_selected", "BACKGROUNDS",
		run_setbackground, BACKGROUND_CHOICE_DX);
}

int run_selecmarquee(config_state& rs)
{
	string root = get_system_marquees_folder(rs);
	return run_select_art_folder(rs, root, "MARQUEES_NOMES",
		"system_marquee_selected", "MARQUEES",
		run_setmarquee, MARQUEE_CHOICE_DX);
}

#define COMMAND_CHOICE_DX 40*int_font_dx_get()

int run_command(config_state& rs)
{
	choice_bag ch;
	// Opcao 16 - alternar tela cheia / janela (primeira opcao, rotulo dinamico)
	ch.insert(ch.end(), choice(run_is_fullscreen_active() ? "MODO JANELA" : "FULL SCREEN", 16));
	// Opcao 15 - trocar resolucao de tela (segunda opcao do menu)
	ch.insert(ch.end(), choice("TROCAR RESOLUCAO DE TELA", 15));
	// Opcao 18 - mudar ordem dos emuladores (terceira opcao, abaixo de trocar resolucao)
	ch.insert(ch.end(), choice("MUDAR ORDEM DOS EMULADORES", 18));
	// Opcao 17 - ativar ou desativar bloqueio de desktop (terceira opcao, abaixo de trocar resolucao)
	ch.insert(ch.end(), choice(run_is_hidedesktop_active() ? "DESBLOQUEAR DESKTOP" : "BLOQUEAR DESKTOP", 17));
	for(script_container::iterator i=rs.script_bag.begin();i!=rs.script_bag.end();++i) {
		if (i->text.find("%s") != string::npos) {
			if (!rs.current_game)
				continue;
		}
		if (i->text.find("%p") != string::npos || i->text.find("%f") != string::npos) {
			if (!rs.current_game)
				continue;
			if (rs.current_game->rom_zip_set_get().size() == 0)
				continue;
		}
		ch.insert(ch.end(), choice(i->name, &*i));
	}
	ch.insert(ch.end(), choice("REMOVER EMULADORES", 2));
	ch.insert(ch.end(), choice("TROCAR TEMA", 3));
	ch.insert(ch.end(), choice("TROCAR BACKGROUND", 7));
	ch.insert(ch.end(), choice("TROCAR MARQUEE", 8));
	ch.insert(ch.end(), choice("SCRAPER", 9));
	ch.insert(ch.end(), choice("REINICIALIZACAO", 4));
	ch.insert(ch.end(), choice("VOLUME", 5));
	if (!NumerarLista){
		ch.insert(ch.end(), choice("NUMERAR LISTA", 6));
	}else{
		ch.insert(ch.end(), choice("REMOVER NUMERACAO", 6));
	}
	choice_bag::iterator i = ch.begin();
	bool done = false; 
	bool leave = false;
	int key;
	void* save = int_save();
	int_restore(save);
	do {
		void* loop_save = int_save();
		key = ch.run(string(" MENU DO SISTEMA"), SECOND_CHOICE_X, SECOND_CHOICE_Y, COMMAND_CHOICE_DX, i);
		if (key == EVENT_ENTER) {
			int r;
			if (i->value_get()>=-1 && i->value_get()<=256) {
				switch (i->value_get()) {
				case 2 : {
					r = 0;
					vector<bool> initial_states(ListaEmuladores.size());
					for (size_t idx = 0; idx < ListaEmuladores.size(); ++idx) {
						initial_states[idx] = emulator_removed_is(ListaEmuladores[idx]);
					}

					do {
						leave = remover_emu(rs);
					} while (!leave);
					ItemSelecionado = 0;

					bool emu_changed = false;
					for (size_t idx = 0; idx < ListaEmuladores.size(); ++idx) {
						if (initial_states[idx] != emulator_removed_is(ListaEmuladores[idx])) {
							emu_changed = true;
							break;
						}
					}

					if (emu_changed) {
						extern adv_conf* g_config_context;
						if (g_config_context) {
							rs.save(g_config_context);
						}
						remover_emu_countdown_restart();
						done = true;
						key = EVENT_ESC_FORCE;
					}
					break;
				}
				case 3 :
					r = 0;
					done = run_selectheme(rs);
					break;
				case 7 :
					r = 0;
					done = run_selecbackground(rs);
					break;
				case 8 :
					r = 0;
					done = run_selecmarquee(rs);
					break;
				case 9 :
					r = 0;
					if (run_scrappermenu(rs) == 1) {
						done = true;
					}
					event_clear();
					int_idle_time_reset();
					key = EVENT_NONE;
					break;
				case 15 :
					r = 0;
					done = run_selectresolution(rs);
					if (advmenu_restart_requested()) {
						done = true;
						key = EVENT_ESC_FORCE;
					}
					break;
				case 18 :
					r = 0;
					done = run_mudar_ordem_emuladores(rs);
					if (advmenu_restart_requested()) {
						done = true;
						key = EVENT_ESC_FORCE;
					}
					break;
				case 17 :
					r = 0;
					run_togglehidedesktop(rs);
					done = true;
					break;
				case 16 :
					r = 0;
					run_switchvideomode(rs);
					done = true;
					if (advmenu_restart_requested()) {
						key = EVENT_ESC_FORCE;
					}
					break;
				case 4 :
					r = 0;
					run_reboot(rs);
					if (advmenu_restart_requested()) {
						done = true;
						key = EVENT_ESC_FORCE;
					}
					break;
				case 5 :
					r = 0;
					run_volume(rs);
					break;
				case 6 :
					NumerarLista = !NumerarLista;
					rs.system_numerar_lista = NumerarLista ? "true" : "false";
					{
						extern adv_conf* g_config_context;
						system_setting_set(g_config_context, "system_numerar_lista", rs.system_numerar_lista);
					}
					done = true;
					r = 0;
					break;	
				case -1 :
					r = 0;
					done = true;
					break;
				default:
					r = -1;
					break;
				}
			} else {
				script* s = static_cast<script*>(i->ptr_get());
				string text = s->text;
				if (rs.current_game) {
					text = subs(text, "%s", rs.current_game->name_without_emulator_get());
					if (rs.current_game->rom_zip_set_get().size()) {
						string path = *rs.current_game->rom_zip_set_get().begin();
						text = subs(text, "%p", path_export(path));
						text = subs(text, "%f", path_export(file_file(path)));
					}
				}
				int_unplug();
				r = target_script(text.c_str());
				int_plug();
			}
			if (r != 0) {
				choice_bag err_ch;
				err_ch.insert(err_ch.end(), choice(rs.script_error, 0));
				choice_bag::iterator err_i = err_ch.begin();
				err_ch.run(" Erro", MSG_CHOICE_X, MSG_CHOICE_Y, MSG_CHOICE_DX, err_i);
			}
		} else if (key == EVENT_ESC || key == EVENT_ESCEMULE || key == EVENT_ESC_FORCE || advmenu_restart_requested()) {
				done = true;
		}
		if (loop_save) {
			int_restore(loop_save);
		}
	} while (!done && !advmenu_restart_requested());
	if (advmenu_restart_requested()) {
		return EVENT_ESC_FORCE;
	}
	event_clear();
	return key;
}

#define MODE_CHOICE_DX 25*int_font_dx_get()

int run_mode(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("TEMA PERSONALIZADO", mode_custom));
	ch.insert(ch.end(), choice("COMPLETO", mode_full));
	ch.insert(ch.end(), choice("MISTO COMPLETO", mode_full_mixed));
	ch.insert(ch.end(), choice("TEXTO", mode_text));
	ch.insert(ch.end(), choice("LISTA", mode_list));
	ch.insert(ch.end(), choice("LISTA MISTURADA", mode_list_mixed));
	ch.insert(ch.end(), choice("MODO MUITO PEQUENO", mode_tile_tiny));
	ch.insert(ch.end(), choice("MODO PEQUENO", mode_tile_small));
	ch.insert(ch.end(), choice("MODO NORMAL", mode_tile_normal));
	ch.insert(ch.end(), choice("MODO GRANDE", mode_tile_big));
	ch.insert(ch.end(), choice("MODO ENORME", mode_tile_enormous));
	ch.insert(ch.end(), choice("MODO GIGANTE", mode_tile_giant));
	ch.insert(ch.end(), choice("ICONES", mode_tile_icon));
	ch.insert(ch.end(), choice("MARQUEE", mode_tile_marquee));
	choice_bag::iterator i = ch.find_by_value(rs.mode_get());
	if (i == ch.end())
		i = ch.begin();
	int key = ch.run(" SELECIONE O MODE DE LISTA", THIRD_CHOICE_X, THIRD_CHOICE_Y, MODE_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.mode_set((listmode_t)i->value_get());
	}
	return key;
}

#define PREVIEW_CHOICE_DX 33*int_font_dx_get()

int run_preview(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("SNAP", preview_snap));
	ch.insert(ch.end(), choice("TITULO", preview_title));
	ch.insert(ch.end(), choice("FOLHETO", preview_flyer));
	ch.insert(ch.end(), choice("GABINETE", preview_cabinet));
	ch.insert(ch.end(), choice("ICONE", preview_icon));
	ch.insert(ch.end(), choice("MARQUEE", preview_marquee));
	choice_bag::iterator i = ch.find_by_value(rs.preview_get());
	if (i == ch.end())
		i = ch.begin();
	int key = ch.run(" SELECIONE O MODO DE VISUALIZACAO", THIRD_CHOICE_X, THIRD_CHOICE_Y, PREVIEW_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.preview_set((listpreview_t)i->value_get());
	}
	return key;
}

#define FAVORITES_CHOICE_DX 20*int_font_dx_get()

int run_favorites(config_state& rs)
{
	choice_bag ch;
	for(pfavorites_container::const_iterator j = rs.favorites.begin();j!=rs.favorites.end();++j) {
		ch.insert(ch.end(), choice((*j)->name_get(), 0));
	}
	choice_bag::iterator i = ch.find_by_desc(rs.include_favorites_get());
	if (i==ch.end())
		i = ch.begin();
	int key = ch.run(" CARREGAR LISTA", THIRD_CHOICE_X, THIRD_CHOICE_Y, FAVORITES_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		string f = i->desc_get();
		rs.include_favorites_set(f);
	}
	return key;
}

void run_favorites_next(config_state& rs)
{
	bool with_or_without_games = false;
	with_or_without_games = rs.menu_systems_activated;
	string next_select = "";
	bool pred_in = false;
	for(pfavorites_container::const_iterator j=rs.favorites.begin();j!=rs.favorites.end();++j) {
		if (pred_in) {
			for(emulator_container::const_iterator k = rs.include_emu_get().begin();k!=rs.include_emu_get().end();++k) {
				if (with_or_without_games || (*j)->has_emu(*k)) {
					next_select = (*j)->name_get();
					pred_in = false;
					break;
				}
			}
		}
		if ((*j)->name_get() == rs.include_favorites_get())
			pred_in = true;
	}
	if (next_select == "" && rs.favorites.begin() != rs.favorites.end())
		next_select = (*rs.favorites.begin())->name_get();
	string f;
	if (next_select != "")
		f = next_select;
	rs.include_favorites_set(f);
}

int run_favorites_move(config_state& rs)
{
	string game = rs.current_game->name_get();
	choice_bag ch;
	for(pfavorites_container::const_iterator j=rs.favorites.begin();j!=rs.favorites.end();++j) {
		bool tag = false;
		if ((*j)->name_get() != "TODOS OS JOGOS") {
			if((*j)->has_game(game))
				tag = true;
			ch.insert(ch.end(), choice((*j)->name_get(), tag, 0));
		}
	}
	choice_bag::iterator i = ch.begin();
	int key = ch.favorites_run(" ADD/REMOVER JOGO A LISTA", THIRD_CHOICE_X, THIRD_CHOICE_Y, FAVORITES_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		for(choice_bag::const_iterator j=ch.begin();j!=ch.end();++j) {
			for(pfavorites_container::const_iterator k=rs.favorites.begin();k!=rs.favorites.end();++k) {
				if((*k)->name_get() == j->desc_get()) {
					(*k)->game_move(game, j->bistate_get());
					break;
				}
			}
		}
	}
	return key;
}

#define EMU_CHOICE_DX 20*int_font_dx_get()

int run_emu(config_state& rs)
{
	choice_bag ch;
	for(pemulator_container::const_iterator j = rs.emu_active.begin();j!=rs.emu_active.end();++j) {
		bool tag = false;
		for(emulator_container::const_iterator k = rs.include_emu_get().begin();k!=rs.include_emu_get().end();++k) {
			if ((*j)->user_name_get() == *k) {
				tag = true;
				break;
			}
		}
		ch.insert(ch.end(), choice((*j)->user_name_get(), tag, 0));
	}
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" EMULADORES INCLUIDOS", SECOND_CHOICE_X, SECOND_CHOICE_Y, EMU_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		emulator_container c;
		for(choice_bag::const_iterator j=ch.begin();j!=ch.end();++j) {
			if (j->bistate_get())
				c.insert(c.end(), j->desc_get());
		}
		rs.include_emu_set(c);
	}
	return key;
}

emulator* run_emu_select(config_state& rs)
{
	choice_bag ch;
	for(emulator_container::const_iterator j = rs.include_emu_get().begin();j!=rs.include_emu_get().end();++j) {
		ch.insert(ch.end(), choice(*j, 0));
	}
	string emu;
	if (ch.size() > 1) {
		choice_bag::iterator i = ch.begin();
		int key = ch.run(" SELECIONAR EMULADOR", THIRD_CHOICE_X, THIRD_CHOICE_Y, EMU_CHOICE_DX, i);
		if (key != EVENT_ENTER)
			return 0;
		emu = i->desc_get();
	} else {
		emu = ch.begin()->desc_get();
	}
	if (rs.menu_systems->user_name_get() == emu)
		return rs.menu_systems;
	for(pemulator_container::const_iterator j = rs.emu_active.begin();j!=rs.emu_active.end();++j) {
		if ((*j)->user_name_get() == emu) {
			return *j;
		}
	}
	return 0;
}

void run_emu_next(config_state& rs)
{
	string next_select = "";
	bool pred_in = false;
	pfavorites_container::const_iterator i;
	for(i=rs.favorites.begin();i!=rs.favorites.end();++i)
		if((*i)->name_get() == rs.include_favorites_get())
			break;
	pemulator_container emu_valid;
	for(pemulator_container::const_iterator j=rs.emu_active.begin();j!=rs.emu_active.end();++j)
		if((*i)->has_emu((*j)->user_name_get()))
			emu_valid.insert(emu_valid.end(), *j);
	for(pemulator_container::const_iterator j=emu_valid.begin();j!=emu_valid.end();++j) {
		if (pred_in)
			next_select = (*j)->user_name_get();
		pred_in = false;
		for(emulator_container::const_iterator k = rs.include_emu_get().begin();k!=rs.include_emu_get().end();++k) {
			if ((*j)->user_name_get() == *k) {
				pred_in = true;
				break;
			}
		}
	}
	if (next_select.length() == 0 && emu_valid.begin() != emu_valid.end())
		next_select = (*emu_valid.begin())->user_name_get();
	emulator_container c;
	if (next_select.length() != 0)
		c.insert(c.end(), next_select);
	rs.include_emu_set(c);	
}

void run_emu_pre(config_state& rs)
{
	string pre_select = "";
	string pre_emu = "";
	pfavorites_container::const_iterator i;
	for(i=rs.favorites.begin();i!=rs.favorites.end();++i)
		if((*i)->name_get() == rs.include_favorites_get())
			break;
	pemulator_container emu_valid;
	for(pemulator_container::const_iterator j=rs.emu_active.begin();j!=rs.emu_active.end();++j)
		if((*i)->has_emu((*j)->user_name_get()))
			emu_valid.insert(emu_valid.end(), *j);
	for(pemulator_container::const_iterator j=emu_valid.begin();j!=emu_valid.end();++j) {
		for(emulator_container::const_iterator k = rs.include_emu_get().begin();k!=rs.include_emu_get().end();++k) {
			if ((*j)->user_name_get() == *k) {
				pre_select = pre_emu;
				break;
			}
		}
		pre_emu = (*j)->user_name_get();
	}
	if (pre_select.length() == 0 && emu_valid.begin() != emu_valid.end())
		pre_select = pre_emu;
	emulator_container c;
	if (pre_select.length() != 0)
		c.insert(c.end(), pre_select);
	rs.include_emu_set(c);
}

#define TYPE_CHOICE_DX 30*int_font_dx_get()

int run_type(config_state& rs)
{
	choice_bag ch;
	for(pcategory_container::const_iterator j = rs.type.begin();j!=rs.type.end();++j) {
		bool tag = rs.include_type_get().find((*j)->name_get()) != rs.include_type_get().end();
		ch.insert(ch.end(), choice((*j)->name_get(), tag, 0));
	}
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" INCLUIR TIPOS", THIRD_CHOICE_X, THIRD_CHOICE_Y, TYPE_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		category_container c;
		for(choice_bag::const_iterator j=ch.begin();j!=ch.end();++j) {
			if (j->bistate_get())
				c.insert(j->desc_get());
		}
		rs.include_type_set(c);
	}
	return key;
}

void run_type_next(config_state& rs)
{
	category* next_select = 0;
	bool all_select = true;
	bool pred_in = false;
	for(pcategory_container::const_iterator j=rs.type.begin();j!=rs.type.end();++j) {
		if (pred_in)
			next_select = *j;
		pred_in = false;
		for(category_container::const_iterator k = rs.include_type_get().begin();k!=rs.include_type_get().end();++k) {
			if ((*j)->name_get() == *k) {
				pred_in = true;
				break;
			}
		}
		if (!pred_in)
			all_select = false;
	}
	category_container c;
	if (!all_select && next_select == 0) {
		for(pcategory_container::const_iterator j=rs.type.begin();j!=rs.type.end();++j) {
			c.insert((*j)->name_get());
		}
	} else {
		if ((all_select || next_select == 0) && rs.type.begin() != rs.type.end())
			next_select = *rs.type.begin();
		if (next_select != 0) {
			c.insert(next_select->name_get());
		}
	}
	rs.include_type_set(c);
}

int run_type_move(config_state& rs)
{
	choice_bag ch;
	if (!rs.current_game)
		return EVENT_ENTER;
	for(pcategory_container::const_iterator j = rs.type.begin();j!=rs.type.end();++j) {
		ch.insert(ch.end(), choice((*j)->name_get(), 0));
	}
	choice_bag::iterator i = ch.find_by_desc(rs.current_game->type_get()->name_get());
	if (i==ch.end())
		i = ch.begin();
	int key = ch.run(" SELECIONE O TIPO DE JOGO", THIRD_CHOICE_X, THIRD_CHOICE_Y, TYPE_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.current_game->user_type_set(rs.type.insert(i->desc_get()));
	}
	return key;
}

#define CLONE_CHOICE_X int_dx_get()/10
#define CLONE_CHOICE_Y int_dy_get()/5
#define CLONE_CHOICE_DX int_dx_get()*5/5

void run_clone(config_state& rs)
{
	choice_bag ch;
	choice_bag::iterator i;
	const game* base;
	rs.current_clone = 0;
	if (!rs.current_game)
		return;
	if (rs.current_game->software_get()) {
		base = &rs.current_game->root_get();
	} else {
		base = rs.current_game;
	}
	ostringstream s;
	s << base->description_get() << ", " << base->manufacturer_get() << ", " << base->year_get();
	ch.insert(ch.end(), choice(s.str(), (void*)base));
	for(pgame_container::const_iterator j = base->clone_bag_get().begin();j!=base->clone_bag_get().end();++j) {
		if (!(*j)->software_get() || (*j)->emulator_get()->type_get() == "mess_mess") {
			ostringstream os;
			os << (*j)->description_get() << ", " << (*j)->manufacturer_get() << ", " << (*j)->year_get();
			switch ((*j)->play_get()) {
			case play_imperfect : os << " [imperfect]"; break;
			case play_preliminary : os << " [preliminary]"; break;
			default: break;
			}
			ch.insert(ch.end(), choice(os.str(), (void*)&**j, (*j)->present_tree_get()));
		}
	}
	i = ch.begin();
	int key = ch.run(" SELECIONE O JOGO CLONE", CLONE_CHOICE_X, CLONE_CHOICE_Y, CLONE_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.current_clone = (game*)i->ptr_get();
	}
}

#define CALIB_CHOICE_DX 30*int_font_dx_get()
#define CALIB_CHOICE_X (int_dx_get()-CALIB_CHOICE_DX)/2
#define CALIB_CHOICE_Y int_dy_get()/2

void run_calib(config_state& rs)
{
	const char* message = 0;
	bool at_least_one = false;
	joystickb_calib_start();
	while (1) {
		const char* ope = joystickb_calib_next();
		if (!ope) {
			if (!at_least_one)
				message = "CALIBRACAO NAO NECESSARIA";
			break;
		}
		choice_bag ch;
		ch.insert(ch.end(), choice(ope, 0));
		choice_bag::iterator i = ch.begin();
		int key = ch.run(" CALIBRACAO DE CONTROLE", CALIB_CHOICE_X, CALIB_CHOICE_Y, CALIB_CHOICE_DX, i);
		if (key != EVENT_ENTER) {
			message = 0;
			break;
		}
		at_least_one = true;
	}
	if (message) {
		choice_bag ch;
		ch.insert(ch.end(), choice(message, 0));
		choice_bag::iterator i = ch.begin();
		ch.run(" CALIBRACAO DE CONTROLE", CALIB_CHOICE_X, CALIB_CHOICE_Y, CALIB_CHOICE_DX, i);
	}
}

#define VOLUME_CHOICE_DX 20*int_font_dx_get()

int run_volume(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("MAXIMO", 0));
	ch.insert(ch.end(), choice("90%", -2));
	ch.insert(ch.end(), choice("80%", -4));
	ch.insert(ch.end(), choice("70%", -6));
	ch.insert(ch.end(), choice("60%", -8));
	ch.insert(ch.end(), choice("50%", -10));
	ch.insert(ch.end(), choice("40%", -12));
	ch.insert(ch.end(), choice("30%", -14));
	ch.insert(ch.end(), choice("20%", -16));
	ch.insert(ch.end(), choice("10%", -20));
	ch.insert(ch.end(), choice("MUDO", -40));
	choice_bag::iterator i = ch.find_by_value(play_attenuation_get());
	if (i == ch.end())
		i = ch.find_by_value(play_attenuation_get() - 1);
	if (i == ch.end())
		i = ch.begin();
	int key = ch.run(" VOLUME", SECOND_CHOICE_X+ 240, SECOND_CHOICE_Y, VOLUME_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.restore_save();
		play_attenuation_set(i->value_get());
		play_mute_set(false);
	}
	return key;
}

#define DIFFICULTY_CHOICE_DX 13*int_font_dx_get()

int run_difficulty(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("PADRAO", difficulty_none));
	ch.insert(ch.end(), choice("MUITO FACIL", difficulty_easiest));
	ch.insert(ch.end(), choice("FACIL", difficulty_easy));
	ch.insert(ch.end(), choice("NORMAL", difficulty_medium));
	ch.insert(ch.end(), choice("DIFICIL", difficulty_hard));
	ch.insert(ch.end(), choice("MUITO DIFICIL", difficulty_hardest));
	choice_bag::iterator i = ch.find_by_value(rs.difficulty_effective);
	if (i == ch.end())
		i = ch.begin();
	int key = ch.run(" DIFICULDADE", SECOND_CHOICE_X, SECOND_CHOICE_Y, DIFFICULTY_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.difficulty_effective = static_cast<difficulty_t>(i->value_get());
	}
	return key;
}

#define MERGE_CHOICE_DX 15*int_font_dx_get()

int run_merge(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("NAO MESCLADO", merge_no));
	ch.insert(ch.end(), choice("SPLIT", merge_differential));
	ch.insert(ch.end(), choice("MESCLADO", merge_parent));
	ch.insert(ch.end(), choice("TODOS", merge_any));
	ch.insert(ch.end(), choice("DESATIVADO", merge_disable));
	choice_bag::iterator i = ch.find_by_value(rs.merge_get());
	if (i == ch.end())
		i = ch.begin();
	int key = ch.run(" TIPO DE ROMS", SECOND_CHOICE_X, SECOND_CHOICE_Y, MERGE_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		rs.merge_set((merge_t)i->value_get());
		for(game_set::const_iterator j=rs.gar.begin();j!=rs.gar.end();++j) {
			if (j->emulator_get()->state_get())
				j->flag_set(rs.gar.is_tree_rom_of_present(j->name_get(), rs.merge_get()), game::flag_tree_present);
		}
	}
	return key;
}

#define XMLMAME_CHOICE_DX 20*int_font_dx_get()

int run_xmlmame(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("LIMPAR XML ORIGINAL", 0));
	ch.insert(ch.end(), choice("CARREGAR XML ORIGINAL", 1));
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" GERENCIAR XML MAME", THIRD_CHOICE_X, THIRD_CHOICE_Y, XMLMAME_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		emulator* emu = 0;
		if (rs.menu_systems->state_get()) {
			for(pemulator_container::iterator e = rs.emu.begin();e!=rs.emu.end();e++) {
				if (emu_tolower((*e)->user_name_get()) == rs.current_game->name_without_emulator_get()) {
					emu = *e;
					break;
				}
			}
		} else {
			for(pemulator_container::iterator e = rs.emu.begin();e!=rs.emu.end();e++) {
				if ((*e)->state_get()) {
					emu = *e;
					break;
				}
			}
		}
		if (emu) {
			switch (i->value_get()) {
				case 0 :
					emu->clean_xml(rs.xml_dir, rs.gar);
					break;
				case 1 :
					emu->update_xml(rs.xml_dir);
					target_flush();
					break;
			}
		}
		emu = 0;
	}
	return key;
}

#define MENU_CHOICE_DX 30*int_font_dx_get()

int run_suballmenu(config_state& rs)
{
	choice_bag ch;
	rs.sub_disable();
	if (rs.type.size() > 1)
		ch.insert(ch.end(), choice(menu_name(rs, "TIPO DE JOGO", EVENT_SETTYPE), 8, rs.current_game != 0));
		ch.insert(ch.end(), choice((rs.menu_systems_activated ? "DESATIVAR MENU DE SISTEMAS" : "ATIVAR MENU DE SISTEMAS"), 14));
		ch.insert(ch.end(), choice("CALIBRACAO", 9));
		ch.insert(ch.end(), choice("SALVAR CONFIGURACOES", 6));
		ch.insert(ch.end(), choice("RESTAURAR CONFIGURACOES", 20));
		ch.insert(ch.end(), choice(menu_name(rs, "TRAVAR CONFIGURACOES", EVENT_LOCK), 11));
		ch.insert(ch.end(), choice(rs.security_exit ? "DESATIVAR ALERTA DE SAIDA" : "ATIVAR ALERTA DE SAIDA", 12));
		ch.insert(ch.end(), choice("GERENCIAR XML MAME", 13));
	choice_bag::iterator i = ch.begin();
	int key;
	bool done = false;
	do {
		void* save = int_save();
		key = ch.run(" CONFIGURACOES", SECOND_CHOICE_X, SECOND_CHOICE_Y, MENU_CHOICE_DX, i);
		if (key == EVENT_ENTER) {
			switch (i->value_get()) {
			case 0 :
				key = run_sort(rs);
				break;
			case 1 :
				key = run_mode(rs);
				break;
			case 2 :
				key = run_preview(rs);
				break;
			case 3 :
				key = run_type(rs);
				break;
			case 4 :
				key = run_favorites(rs);
				break;
			case 6 :
				rs.restore_save();
				break;
			case 20 :
				rs.restore_load();
				break;
			case 8 :
				key = run_type_move(rs);
				break;
			case 9 :
				run_calib(rs);
				break;
			case 11 :
				rs.lock_effective = !rs.lock_effective;
				break;
			case 12 :
				rs.security_exit = !rs.security_exit;
				break;
			case 13 :
				key = run_xmlmame(rs);
				break;
			case 14 :
				rs.menu_systems_activated = !rs.menu_systems_activated;
				if(!rs.menu_systems_activated && rs.menu_systems->state_get() && rs.current_game != 0) {
					emulator_container c;
					for(pemulator_container::const_iterator ei=rs.emu_active.begin();ei!=rs.emu_active.end();) {
						if(emu_tolower((*ei)->user_name_get()) == rs.current_game->name_without_emulator_get()) {
							c.insert(c.end(), (*ei)->user_name_get());
							break;
						} else if(++ei == rs.emu_active.end()) {
							c.insert(c.end(), (*rs.emu_active.begin())->user_name_get());
						}
					}
					rs.include_emu_set(c);
				}
				if(rs.menu_systems_activated && !rs.menu_systems->state_get()) {
					emulator_container c;
					c.insert(c.end(), rs.menu_systems->user_name_get());
					rs.include_emu_set(c);
				}
				break;
			}
		} else if (key == EVENT_ESC) {
			done = true;
		}
		int_restore(save);
		if (key == EVENT_ENTER || key == EVENT_MENU)
			done = true;
	} while (!done);
	rs.sub_enable();
	return key;
}

int run_subthismenu(config_state& rs)
{
	bool is_favorites_allGames = (rs.include_favorites_get() == "TODOS OS JOGOS");
	bool enable_filtertype = (rs.favorites_filtertype || is_favorites_allGames);
	choice_bag ch;
	ch.insert(ch.end(), choice(menu_name(rs, "ORDEM", EVENT_SORT), 0));
	ch.insert(ch.end(), choice(menu_name(rs, "MODO", EVENT_MODE), 1));
	ch.insert(ch.end(), choice(menu_name(rs, "VISUALIZAR", EVENT_PREVIEW), 2));
	if (enable_filtertype)	{
		ch.insert(ch.end(), choice(menu_name(rs, "TIPOS", EVENT_TYPE), 3));
		ch.insert(ch.end(), choice(menu_name(rs, "FILTROS", EVENT_ATTRIB), 11, rs.include_emu_get().size() != 0));
	}
	string title;
	if (rs.sub_has()) {
		title = " LISTANDO EMULADORES";
	} else {
		title = " LISTANDO MULTIPLOS";
	}
	choice_bag::iterator i = ch.begin();
	int key;
	bool done = false;
	do {
		void* save = int_save();
		key = ch.run(title, SECOND_CHOICE_X, SECOND_CHOICE_Y, MENU_CHOICE_DX, i);
		if (key == EVENT_ENTER) {
			emulator* emu;
			switch (i->value_get()) {
			case 0 :
				key = run_sort(rs);
				break;
			case 1 :
				key = run_mode(rs);
				break;
			case 2 :
				key = run_preview(rs);
				break;
			case 3 :
				key = run_type(rs);
				break;
			case 5 :
				rs.sub_get().restore_save();
				break;
			case 6 :
				rs.sub_get().sort_unset();
				break;
			case 7 :
				rs.sub_get().mode_unset();
				break;
			case 8 :
				rs.sub_get().preview_unset();
				break;
			case 9 :
				rs.sub_get().include_type_unset();
				break;
			case 10 :
				break;
			case 11 :
				emu = run_emu_select(rs);
				if (emu) {
					key = emu->attrib_run(FOURTH_CHOICE_X, FOURTH_CHOICE_Y);
				} else {
					key = EVENT_ESC;
				}
				break;
			}
		} else if (key == EVENT_ESC) {
			done = true;
		}
		int_restore(save);
		if (key == EVENT_ENTER || key == EVENT_MENU)
			done = true;
	} while (!done);
	return key;
}

int run_subfavoritesmenu(config_state& rs)
{
	choice_bag ch;
	ch.insert(ch.end(), choice(menu_name(rs, "CARREGAR LISTA", EVENT_FAVORITES_NEXT), 0));
	ch.insert(ch.end(), choice(menu_name(rs, "ADD/REM JOGOS", EVENT_SETFAVORITES), 1, rs.current_game != 0));
	string text_filtertype = rs.favorites_filtertype ? "DESATIVAR FILTRO/TIPOS" : "ATIVAR FILTRO/TIPOS"; 
	ch.insert(ch.end(), choice(text_filtertype, 2));
	choice_bag::iterator i = ch.begin();
	int key;
	bool done = false;
	do {
		void* save = int_save();
		key = ch.run(" LISTA DE FAVORITOS", SECOND_CHOICE_X, SECOND_CHOICE_Y, MENU_CHOICE_DX, i);
		if (key == EVENT_ENTER) {
			switch (i->value_get()) {
			case 0 :
				key = run_favorites(rs);
				break;
			case 1 :
				key = run_favorites_move(rs);
				break;
			case 2 :
				rs.favorites_filtertype = !rs.favorites_filtertype;
				break;
			}
		} else if (key == EVENT_ESC) {
			done = true;
		}
		int_restore(save);
		if (key == EVENT_ENTER || key == EVENT_MENU)
			done = true;
	} while (!done);
	return key;
}

int run_submenu(config_state& rs)
{
	choice_bag ch;
	if (!rs.console_mode) {
		ch.insert(ch.end(), choice("LISTANDO", 1));
		ch.insert(ch.end(), choice("CONFIGURACOES", 0));
		ch.insert(ch.end(), choice("LISTA DE FAVORITOS", 2));
		if (rs.emu.size() > 1)
			ch.insert(ch.end(), choice(menu_name(rs, "EMULADORES", EVENT_EMU_NEXT), 7));
		if (!rs.menu_systems->state_get())
			ch.insert(ch.end(), choice("TIPOS DE ROMS", 3));
		ch.insert(ch.end(), choice("VOLUME", 16));
		ch.insert(ch.end(), choice("DIFICULDADE", 17));
		ch.insert(ch.end(), choice(menu_name(rs, "MENU DO SISTEMA", EVENT_COMMAND), 8));
		ch.insert(ch.end(), choice(menu_name(rs, "CLONE", EVENT_CLONE), 15));
		ch.insert(ch.end(), choice(menu_name(rs, "AJUDA", EVENT_HELP), 10));
		ch.insert(ch.end(), choice(menu_name(rs, "MAME INFO", EVENT_MINFO), 11));
		ch.insert(ch.end(), choice("ESTATISTICAS", 18));
	} else {
		ch.insert(ch.end(), choice(menu_name(rs, "AJUDA", EVENT_HELP), 10));
		if (rs.emu.size() > 1)
			ch.insert(ch.end(), choice(menu_name(rs, "EMULADORES", EVENT_EMU_NEXT), 7));
		ch.insert(ch.end(), choice("VOLUME", 16));
		ch.insert(ch.end(), choice("DIFICULDADE", 17));
		if (rs.script_bag.size()!=0)
			ch.insert(ch.end(), choice(menu_name(rs, "MENU DO SISTEMA", EVENT_COMMAND), 8));
	}
	if (rs.exit_mode == exit_normal || rs.exit_mode == exit_all) {
		ch.insert(ch.end(), choice(menu_name(rs, "SAIR", EVENT_ESC), 19));
	}
	if (rs.exit_mode == exit_shutdown || rs.exit_mode == exit_all) {
		ch.insert(ch.end(), choice(menu_name(rs, "DESLIGAR", EVENT_OFF), 20));
	}
	choice_bag::iterator i = ch.begin();
	int key;
	bool done = false;
	int ret = EVENT_NONE;
	do {
		void* save = int_save();
		key = ch.run(" MENU", FIRST_CHOICE_X, FIRST_CHOICE_Y, MENU_CHOICE_DX, i);
		if (key == EVENT_ENTER) {
			switch (i->value_get()) {
			case 0 :
				key = run_suballmenu(rs);
				break;
			case 1 :
				key = run_subthismenu(rs);
				break;
			case 2 :
				key = run_subfavoritesmenu(rs);
				break;
			case 3 :
				key = run_merge(rs);
				break;
			case 7 :
				key = run_emu(rs);
				break;
			case 8 :
				key = run_command(rs);
				if (key == EVENT_ESC || key == EVENT_ESCEMULE) {
					key = EVENT_NONE;
				} else if (key == EVENT_ESC_FORCE || advmenu_restart_requested()) {
					ret = EVENT_ESC_FORCE;
					done = true;
				}
				break;
			case 10 :
				run_help(rs);
				break;
			case 11 :
				run_subInfohistory(rs);
				break;
			case 15 :
				done = true;
				ret = EVENT_CLONE;
				break;
			case 16 :
				key = run_volume(rs);
				break;
			case 17 :
				key = run_difficulty(rs);
				break;
			case 18 :
				run_stat(rs);
				break;
			case 19 :
				done = true;
				ret = EVENT_ESC;
				break;
			case 20 :
				done = true;
				ret = EVENT_OFF;
				break;
			}
		} else if (key == EVENT_ESC || key == EVENT_ESCEMULE) {
			done = true;
		} else if (key == EVENT_ESC_FORCE || advmenu_restart_requested()) {
			ret = EVENT_ESC_FORCE;
			done = true;
		}
		int_restore(save);
		if (key == EVENT_MENU || key == EVENT_ENTER)
			done = true;
	} while (!done && !advmenu_restart_requested());
	if (advmenu_restart_requested()) {
		return EVENT_ESC_FORCE;
	}
	return ret;
}

void run_help(config_state& rs)
{
	string img_help = "";
	emulator* emu_actual = 0;
	if (rs.menu_systems->state_get()) {
		emu_actual = rs.menu_systems;
	} else {
		for(pemulator_container::iterator k = rs.emu.begin();k!=rs.emu.end();k++) {
			if ((*k)->state_get() == 1) {
				emu_actual = *k;
				break;
			}
		}
	}
	if (rs.mode_get() == mode_custom) {
		string lay_path = emu_actual->custom_file_path_get();
		for(playout_container::iterator j = rs.lay_cont.begin();j!=rs.lay_cont.end();j++) {
			if((*j)->name_get() == lay_path) {
				img_help = (*j)->custom_help_path_get();
				break;
			}
		}
	} else {
		img_help = emu_actual->nocustom_help_path_get();
		if (img_help == "" || img_help == "default")
			img_help = rs.ui_help;
	}
	bool wait = true;
	int_clear(COLOR_HELP_NORMAL.background);
	if (img_help != "" && img_help != "none") {
		wait = int_clip(img_help, true);
	} else {
		if (rs.ui_back != "none") {
			unsigned x, y;
			int_image(rs.ui_back, x, y);
		}
		int_clear_alpha(rs.ui_left, rs.ui_top, int_dx_get() - rs.ui_left - rs.ui_right, int_dy_get() - rs.ui_top - rs.ui_bottom, COLOR_HELP_NORMAL.background);
		int y = rs.ui_top;
		int xt = rs.ui_left + 2*int_font_dx_get();
		int xd = rs.ui_left + (2+12)*int_font_dx_get();
		ostringstream os;
		os << video_size_x() << "x" << video_size_y();
		if (video_vclock()) os << "@" << video_vclock() << "Hz";
		os << "  (" << rs.video_sizex << "x" << rs.video_sizey << ")";
		y += int_font_dy_get();
		int_put_alpha(xt, y, "VIDEO SIZE:", COLOR_HELP_TAG);
		int_put_alpha(xd, y, os.str(), COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		y += int_font_dy_get();
		int_put_alpha(xt, y, "In the game menu:", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		if (rs.console_mode) {
			int_put_alpha(xt, y, event_name(EVENT_ESC), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Main menu", COLOR_HELP_NORMAL);
		} else {
			int_put_alpha(xt, y, event_name(EVENT_MENU), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Main menu", COLOR_HELP_NORMAL);
		}
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_ENTER), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Run the current game/On menu accept the choice", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_SPACE), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Next preview mode/On menu change the option", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_MODE), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Next menu mode", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		if (rs.exit_mode == exit_normal || rs.exit_mode == exit_all) {
			if (!rs.console_mode) {
				int_put_alpha(xt, y, event_name(EVENT_ESC), COLOR_HELP_TAG);
				int_put_alpha(xd, y, "Exit", COLOR_HELP_NORMAL);
				y += int_font_dy_get();
			}
		}
		if (rs.exit_mode == exit_shutdown || rs.exit_mode == exit_all) {
			int_put_alpha(xt, y, event_name(EVENT_OFF), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Shutdown", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		if (rs.favorites.size() > 1) {
			int_put_alpha(xt, y, event_name(EVENT_FAVORITES_NEXT), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Next game list", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		if (rs.type.size() > 1) {
			int_put_alpha(xt, y, event_name(EVENT_TYPE), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Next game type", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		if (!rs.console_mode) {
			int_put_alpha(xt, y, event_name(EVENT_ATTRIB), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Include/Exclude games by attribute", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, event_name(EVENT_SORT), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Select the game sort method", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		int_put_alpha(xt, y, event_name(EVENT_EMU_PRE), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Previous emulator", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_EMU_NEXT), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Next emulator", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		if (!rs.console_mode) {
			int_put_alpha(xt, y, event_name(EVENT_COMMAND), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Commands", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		if (rs.favorites.size() > 1) {
			int_put_alpha(xt, y, event_name(EVENT_SETFAVORITES), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Change the current game lists", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		if (rs.type.size() > 1) {
			int_put_alpha(xt, y, event_name(EVENT_SETTYPE), COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Change the current game type", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
		int_put_alpha(xt, y, event_name(EVENT_CLONE), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Run a clone", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_ROTATE), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Rotate the screen", COLOR_HELP_NORMAL);
		y += int_font_dy_get();

		y += int_font_dy_get();
		int_put_alpha(xt, y, "In the submenus:", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_ENTER), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Accept", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_DEL), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Unselect all", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_INS), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Select all", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_SPACE), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Toggle (+ include, - exclude, * required)", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		int_put_alpha(xt, y, event_name(EVENT_ESC), COLOR_HELP_TAG);
		int_put_alpha(xd, y, "Cancel", COLOR_HELP_NORMAL);
		y += int_font_dy_get();
		if (rs.console_mode) {
			y += int_font_dy_get();
			int_put_alpha(xt, y, "In the emulators:", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, "F1", COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Help", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, "5 6 7 8", COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Insert Coins", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, "1 2 3 4", COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Start Player 1, 2, 3, 4", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, "CTRL ALT SPACE", COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Buttons Player 1", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, "ARROWS", COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Move Player 1", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
			int_put_alpha(xt, y, "ESC", COLOR_HELP_TAG);
			int_put_alpha(xd, y, "Return to the menu", COLOR_HELP_NORMAL);
			y += int_font_dy_get();
		}
	}
	if (wait)
		int_event_get();
}

#define INFOMAME_CHOICE_DX 15*int_font_dx_get()

void run_Infohistory(const string& file, const string& type, const string& hash, const string& rom)
{
	textview tview;
	tview.insert_file(file, type, hash, rom);
	string title = (type == "mamehistory") ? "MAME HISTORY: " + rom : "MAME INFO: " + rom;
	tview.run(title);
}

void run_subInfohistory(config_state& rs)
{
	if (!rs.current_game)
		return;
	string mamehistory_file = file_file(rs.mame_history);
	string mameinfo_file = file_file(rs.mame_info);
	string emu_type = rs.current_game->emulator_get()->type_get();
	string rom = rs.current_game->name_without_emulator_get();
	string hash = rs.current_game->name_hash_get();
	if (hash == "")
		hash = "info";
	choice_bag ch;
	if ((emu_type == "advmame" || emu_type == "mame" || emu_type == "sdlmame" || emu_type == "mess_mess") &&
	    (mamehistory_file != "" && mamehistory_file != "none"))
	{
		ch.insert(ch.end(), choice("Mame History", 0));
	}
	if ((emu_type == "advmame" || emu_type == "mame" || emu_type == "sdlmame") &&
	    (mameinfo_file != "" && mameinfo_file != "none"))
	{
		ch.insert(ch.end(), choice("Mame Info", 1));
	}
	choice_bag::iterator i = ch.begin();
	if (ch.size() == 0)
		return;
	if (ch.size() == 1) {
		if (i->desc_get() == "Mame History")
			run_Infohistory(rs.mame_history, "mamehistory", hash, rom);
		else
			run_Infohistory(rs.mame_info, "mameinfo", hash, rom);
		return;
	}
	bool done = false;
	do {
		int key = ch.run("Info/History", SECOND_CHOICE_X, SECOND_CHOICE_Y, INFOMAME_CHOICE_DX, i);
		if (key == EVENT_ENTER) {
			switch (i->value_get()) {
				case 0 :
					run_Infohistory(rs.mame_history, "mamehistory", hash, rom);
					done = true;
					break;
				case 1 :
					run_Infohistory(rs.mame_info, "mameinfo", hash, rom);
					done = true;
					break;
			}
		}
		if (key == EVENT_ESC || key == EVENT_MENU)
			done = true;
	} while (!done);
}

#define STAT_MAX 10

void stat_insert(const game* (&map)[STAT_MAX], unsigned (&val)[STAT_MAX], const game* g, unsigned v)
{
	for(unsigned i=0;i<STAT_MAX;++i) {
		if (!map[i] || val[i] < v) {
			for(unsigned j=STAT_MAX-1;j>i;--j) {
				map[j] = map[j-1];
				val[j] = val[j-1];
			}
			map[i] = g;
			val[i] = v;
			return;
		}
	}
}

string stat_time(unsigned v)
{
	ostringstream os;
	os << (v/3600) << ":" << setw(2) << setfill('0') << ((v/60)%60);
	return os.str();
}

string stat_int(unsigned v)
{
	ostringstream os;
	os << v;
	return os.str();
}

string stat_perc(unsigned v, unsigned t)
{
	ostringstream os;
	if (t)
		os << stat_int(v * 100 / t) << "%";
	else
		os << stat_int(0) << "%";
	return os.str();
}

void run_stat(config_state& rs)
{
	unsigned total_count = 0;
	unsigned total_session = 0;
	unsigned total_time = 0;
	unsigned select_count = 0;
	unsigned select_session = 0;
	unsigned select_time = 0;
	const game* most_session_map[STAT_MAX] = { 0, 0, 0 };
	const game* most_time_map[STAT_MAX] = { 0, 0, 0 };
	const game* most_timepersession_map[STAT_MAX] = { 0, 0, 0 };
	unsigned most_session_val[STAT_MAX] = { 0, 0, 0 };
	unsigned most_time_val[STAT_MAX] = { 0, 0, 0 };
	unsigned most_timepersession_val[STAT_MAX] = { 0, 0, 0 };
	unsigned n;
	int y = rs.ui_top;
	int xn = rs.ui_left + 2*int_font_dx_get();
	int xs = rs.ui_left + (2+1*8)*int_font_dx_get();
	int xt = rs.ui_left + (2+2*8)*int_font_dx_get();
	int xp = rs.ui_left + (2+3*8)*int_font_dx_get();
	int xe = rs.ui_left + (2+4*8)*int_font_dx_get();
	n = ((int_dy_get() - rs.ui_top - rs.ui_bottom) / int_font_dy_get() - 12) / 3;
	if (n > STAT_MAX)
		n = STAT_MAX;
	int_clear(COLOR_HELP_NORMAL.background);
	if (rs.ui_back != "none") {
		unsigned img_x, img_y;
		int_image(rs.ui_back, img_x, img_y);
	}
	int_clear_alpha(rs.ui_left, rs.ui_top, int_dx_get() - rs.ui_left - rs.ui_right, int_dy_get() - rs.ui_top - rs.ui_bottom, COLOR_HELP_NORMAL.background);
	for(game_set::const_iterator i=rs.gar.begin();i!=rs.gar.end();++i) {
		unsigned session;
		unsigned time;
		unsigned timepersession;
		if (i->emulator_get()->tree_get())
			session = i->session_tree_get();
		else
			session = i->session_get();
		if (i->emulator_get()->tree_get())
			time = i->time_tree_get();
		else
			time = i->time_get();
		if (session)
			timepersession = time / session;
		else
			timepersession = 0;
		total_count += 1;
		total_session += session;
		total_time += time;
		if (!i->emulator_get()->state_get())
			continue;
		if (!i->type_derived_get()->state_get())
			continue;
		if (!i->emulator_get()->filter(*i))
			continue;
		select_count += 1;
		select_session += session;
		select_time += time;
		stat_insert(most_session_map, most_session_val, &*i, session);
		stat_insert(most_time_map, most_time_val, &*i, time);
		stat_insert(most_timepersession_map, most_timepersession_val, &*i, timepersession);
	}
	y += int_font_dy_get();
	int_put_right_alpha(xs, y, xt-xs, "Listed", COLOR_HELP_TAG);
	int_put_right_alpha(xt, y, xp-xt, "Total", COLOR_HELP_TAG);
	int_put_right_alpha(xp, y, xe-xp, "Perc", COLOR_HELP_TAG);
	{
		y += int_font_dy_get();
		int_put_alpha(xn, y, "Games", COLOR_HELP_TAG);
		int_put_right_alpha(xs, y, xt-xs, stat_int(select_count), COLOR_HELP_NORMAL);
		int_put_right_alpha(xt, y, xp-xt, stat_int(total_count), COLOR_HELP_NORMAL);
		int_put_right_alpha(xp, y, xe-xp, stat_perc(select_count, total_count), COLOR_HELP_NORMAL);
	}
	{
		y += int_font_dy_get();
		int_put_alpha(xn, y, "Play", COLOR_HELP_TAG);
		int_put_right_alpha(xs, y, xt-xs, stat_int(select_session), COLOR_HELP_NORMAL);
		int_put_right_alpha(xt, y, xp-xt, stat_int(total_session), COLOR_HELP_NORMAL);
		int_put_right_alpha(xp, y, xe-xp, stat_perc(select_session, total_session), COLOR_HELP_NORMAL);
	}
	{
		y += int_font_dy_get();
		int_put_alpha(xn, y, "Time", COLOR_HELP_TAG);
		int_put_right_alpha(xs, y, xt-xs, stat_time(select_time), COLOR_HELP_NORMAL);
		int_put_right_alpha(xt, y, xp-xt, stat_time(total_time), COLOR_HELP_NORMAL);
		int_put_right_alpha(xp, y, xe-xp, stat_perc(select_time, total_time), COLOR_HELP_NORMAL);
	}
	xs = (1+7)*int_font_dx_get();
	xe = (1+7+5)*int_font_dx_get();
	xt = (1+7+5+2)*int_font_dx_get();
	if (n>0 && most_time_map[0]) {
		y += int_font_dy_get();
		y += int_font_dy_get();
		int_put_alpha(xn, y, "Most time", COLOR_HELP_TAG);
		for(unsigned i=0;i<n && most_time_map[i];++i) {
			y += int_font_dy_get();
			int_put_right_alpha(xn, y, xs-xn, stat_time(most_time_val[i]), COLOR_HELP_NORMAL);
			int_put_right_alpha(xs, y, xe-xs, stat_perc(most_time_val[i], select_time), COLOR_HELP_NORMAL);
			int_put_alpha(xt, y, most_time_map[i]->description_get(), COLOR_HELP_NORMAL);
		}
	}
	if (n>0 && most_session_map[0]) {
		ostringstream os;
		y += int_font_dy_get();
		y += int_font_dy_get();
		int_put_alpha(xn, y, "Most play", COLOR_HELP_TAG);
		for(unsigned i=0;i<n && most_session_map[i];++i) {
			y += int_font_dy_get();
			int_put_right_alpha(xn, y, xs-xn, stat_int(most_session_val[i]), COLOR_HELP_NORMAL);
			int_put_right_alpha(xs, y, xe-xs, stat_perc(most_session_val[i], select_session), COLOR_HELP_NORMAL);
			int_put_alpha(xt, y, most_session_map[i]->description_get(), COLOR_HELP_NORMAL);
		}
	}
	if (n>0 && most_timepersession_map[0]) {
		ostringstream os;
		y += int_font_dy_get();
		y += int_font_dy_get();
		int_put_alpha(xn, y, "Most time per play", COLOR_HELP_TAG);
		for(unsigned i=0;i<n && most_timepersession_map[i];++i) {
			y += int_font_dy_get();
			int_put_right_alpha(xn, y, xs-xn, stat_time(most_timepersession_val[i]), COLOR_HELP_NORMAL);
			int_put_alpha(xt, y, most_timepersession_map[i]->description_get(), COLOR_HELP_NORMAL);
		}
	}
	int_event_get();
}

int run_exit(config_state& rs)
{
	int dx = int_font_dx_get() * 10;
	int x = (int_dx_get() - dx) / 2;
	int y = int_dy_get() / 3;
	choice_bag ch;
	ch.insert(ch.end(), choice("Continue", 0));
	if (rs.exit_mode == exit_normal || rs.exit_mode == exit_all) {
		ch.insert(ch.end(), choice("    Sair", 1));
	}
	if (rs.exit_mode == exit_shutdown || rs.exit_mode == exit_all) {
		ch.insert(ch.end(), choice("Poweroff", 2));
	}
	choice_bag::iterator i = ch.begin();
	int ret = EVENT_NONE;
	int key = ch.run("", x, y, dx+10, i);
	if (key == EVENT_ENTER) {
		switch (i->value_get()) {
		case 0 :
			break;
		case 1 :
			ret = EVENT_ESC;
			break;
		case 2 :
			ret = EVENT_OFF;
			break;
		}
	}
	return ret;
}
