/*
 * This file is part of the Advance project.
 *
 * Copyright (C) 1999, 2000, 2001, 2002, 2003, 2004 Andrea Mazzoleni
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
#include "text.h"
#include "emulator.h"
#include "submenu.h"
#include "common.h"
#include "menu.h"
#include "game.h"
#include "mconfig.h"
#include "advance.h"
#include <fstream>
#include <sstream>
#include "play.h"
#include <iomanip>
#include <algorithm>

// =============================================================================
// CORREÇÃO DE COMPILAÇÃO (MinGW)
// Define a versão mínima do Windows alvo para expor SendInput, INPUT, etc.
// Deve vir ANTES de qualquer inclusão de <windows.h>.
// =============================================================================
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <windows.h>
#include <tlhelp32.h> // Necessário para KillProcessTree
#include <string>  
#include <iostream> 
#include <mmsystem.h>
#include <vector>

// Fallback para cabeçalhos MinGW muito antigos que não definem MAPVK_VK_TO_VSC
#ifndef MAPVK_VK_TO_VSC
#define MAPVK_VK_TO_VSC 0
#endif

// NOVO: para event_sequence_get() / event_is_active() usados em run_process()
#include "event.h"

void FecharJanelaAtiva() {
    HWND hWnd = GetForegroundWindow();
    if (hWnd == NULL) return;

    // Obtém o título da janela em primeiro plano
    char title[256];
    GetWindowTextA(hWnd, title, sizeof(title));

    // Nunca fecha a janela do próprio AdvMenuPlus
    if (strstr(title, "AdvMenuPlus By GD Games") != NULL) {
        return;
    }

    PostMessage(hWnd, WM_CLOSE, 0, 0);

    if (IsWindow(hWnd)) {
        PostMessage(hWnd, WM_SYSCOMMAND, SC_CLOSE, 0);
    }

    if (IsWindow(hWnd)) {
        DWORD processoId;
        GetWindowThreadProcessId(hWnd, &processoId);
        HANDLE hProcesso = OpenProcess(PROCESS_TERMINATE, FALSE, processoId);
        if (hProcesso) {
            TerminateProcess(hProcesso, 0);
            CloseHandle(hProcesso);
        }
    }
}

using namespace std;

// =============================================================================
// Helpers de envio de tecla para janela-alvo
// =============================================================================
static void SendKeyToHwnd(HWND hwnd, WORD vk, bool extended)
{
    if (!hwnd || !IsWindow(hwnd))
        return;

    UINT scanCode = MapVirtualKey(vk, MAPVK_VK_TO_VSC);

    LPARAM lParamDown = 1 | ((LPARAM)scanCode << 16);
    LPARAM lParamUp   = lParamDown | (LPARAM)0x40000000 | (LPARAM)0x80000000;
    if (extended) {
        lParamDown |= (LPARAM)0x01000000;
        lParamUp   |= (LPARAM)0x01000000;
    }

    PostMessage(hwnd, WM_KEYDOWN, vk, lParamDown);
    PostMessage(hwnd, WM_KEYUP,   vk, lParamUp);
}

static bool ForceForegroundWindow(HWND hwnd)
{
    if (!hwnd || !IsWindow(hwnd))
        return false;
    if (GetForegroundWindow() == hwnd)
        return true;

    HWND  fgWnd    = GetForegroundWindow();
    DWORD fgThread = fgWnd ? GetWindowThreadProcessId(fgWnd, NULL) : 0;
    DWORD tgThread = GetWindowThreadProcessId(hwnd, NULL);
    DWORD curThread = GetCurrentThreadId();

    bool attFg = false;
    bool attTg = false;

    if (fgThread != 0 && fgThread != curThread)
        attFg = AttachThreadInput(curThread, fgThread, TRUE) != 0;
    if (tgThread != curThread && tgThread != fgThread)
        attTg = AttachThreadInput(curThread, tgThread, TRUE) != 0;

    ShowWindow(hwnd, SW_RESTORE);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);

    if (attTg) AttachThreadInput(curThread, tgThread, FALSE);
    if (attFg) AttachThreadInput(curThread, fgThread, FALSE);

    return GetForegroundWindow() == hwnd;
}

static void SendKeyViaInput(WORD vk, bool extended)
{
    INPUT inputs[2];
    memset(inputs, 0, sizeof(inputs));

    UINT scanCode = MapVirtualKey(vk, MAPVK_VK_TO_VSC);

    inputs[0].type       = INPUT_KEYBOARD;
    inputs[0].ki.wVk     = vk;
    inputs[0].ki.wScan   = (WORD)scanCode;
    inputs[0].ki.dwFlags = KEYEVENTF_SCANCODE;
    if (extended) inputs[0].ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;

    inputs[1] = inputs[0];
    inputs[1].ki.dwFlags |= KEYEVENTF_KEYUP;

    SendInput(2, inputs, sizeof(INPUT));
}

static void SendKeyToGameWindow(HWND hwnd, WORD vk, bool extended, bool allow_input_fallback)
{
    if (!hwnd || !IsWindow(hwnd))
        return;

    SendKeyToHwnd(hwnd, vk, extended);

    if (allow_input_fallback) {
        if (ForceForegroundWindow(hwnd)) {
            Sleep(30);
            SendKeyViaInput(vk, extended);
        }
    }
}

static void KillProcessTree(DWORD processID)
{
    if (processID == 0) return;

    std::vector<DWORD> pids;
    pids.push_back(processID);
    
    bool found = true;
    while (found) {
        found = false;
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE) break;
        
        PROCESSENTRY32 pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32);
        
        if (Process32First(hSnapshot, &pe32)) {
            do {
                for (size_t i = 0; i < pids.size(); ++i) {
                    if (pe32.th32ParentProcessID == pids[i]) {
                        bool already_added = false;
                        for (size_t j = 0; j < pids.size(); ++j) {
                            if (pids[j] == pe32.th32ProcessID) {
                                already_added = true;
                                break;
                            }
                        }
                        if (!already_added) {
                            pids.push_back(pe32.th32ProcessID);
                            found = true;
                        }
                    }
                }
            } while (Process32Next(hSnapshot, &pe32));
        }
        CloseHandle(hSnapshot);
    }
    
    for (int i = (int)pids.size() - 1; i >= 0; --i) {
        HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pids[i]);
        if (hProcess) {
            TerminateProcess(hProcess, 0);
            CloseHandle(hProcess);
        }
    }
}

static bool spawn_check(int r, bool ignore_error)
{
	if (r == -1) {
		if (!ignore_error)
			target_err("Error process not executed with errno %d.\n", (unsigned)errno);
		return false;
	} else if (WIFSTOPPED(r)) {
		if (!ignore_error)
			target_err("Error process stopped with signal %d.\n", (unsigned)WSTOPSIG(r));
		return false;
	} else if (WIFSIGNALED(r)) {
		if (!ignore_error)
			target_err("Error process terminated with signal %d.\n", (unsigned)WTERMSIG(r));
		return false;
	} else if (WIFEXITED(r)) {
		if (WEXITSTATUS(r) != 0) {
			if (!ignore_error)
				target_err("Error process exited with status %d.\n", (unsigned)WEXITSTATUS(r));
			return false;
		}
		return true;
	} else {
		if (!ignore_error)
			target_err("Unknown process error code %d.\n", (unsigned)r);
		return false;
	}
}

static string quotes_remove(const char* s)
{
	string r = s ? s : "";
	if (r.length() >= 2 && r[0] == '"' && r[r.length()-1] == '"')
		return r.substr(1, r.length()-2);
	return r;
}

#define ATTRIB_CHOICE_DX 21*int_font_dx_get()

emulator::emulator(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: config(0), state(false), name(Aname), has_atleastarom(false)
{
	char path[FILE_MAXPATH];
	config = new config_emulator_state;
	user_exe_path = Aexe_path;
	user_cmd_arg = Acmd_arg;
	if (user_exe_path.length()) {
		string nodash_path = user_exe_path;
		if (nodash_path.length()>0 && nodash_path[0]=='-')
			nodash_path.erase(0, 1);
		if (target_search(path, FILE_MAXPATH, nodash_path.c_str()) != 0) {
			config_exe_path = path_abs(path_import(nodash_path), dir_cwd());
		} else {
			config_exe_path = path_import(path);
		}
	} else {
		config_exe_path = "";
	}
	exclude_missing_orig = exclude;
}

emulator::~emulator()
{
	delete config;
}

string emulator::attrib_compile(const string& value0, const string& value1)
{
	string result = "\"" + user_name_get() + "\" " + value0 + " " + value1;
	return result;
}

void emulator::attrib_load()
{
	exclude_missing_effective = exclude_missing_orig;
}

void emulator::attrib_save()
{
	exclude_missing_orig = exclude_missing_effective;
}

bool emulator::attrib_set(const string& value0, const string& value1)
{
	if (value0 == "missing") {
		if (!tristate(exclude_missing_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void emulator::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	conf_string_set(config_context, section, tag, attrib_compile("missing", tristate(exclude_missing_orig)).c_str());
}

bool is_bios_name(const string& raw_name)
{
	if (raw_name.empty())
		return false;

	string name = raw_name;
	size_t slash = name.find_last_of("/\\");
	if (slash != string::npos)
		name = name.substr(slash + 1);

	size_t dot = name.rfind('.');
	if (dot != string::npos)
		name = name.substr(0, dot);

	string lower;
	lower.reserve(name.length());
	for (size_t i = 0; i < name.length(); ++i) {
		lower += (char)tolower((unsigned char)name[i]);
	}

	static const char* const bios_table[] = {
		// SNK / Neo Geo
		"neogeo", "aes", "neocdz", "ngpc", "hng64",

		// Sega / Sammy
		"awbios", "naomi", "naomi2", "hikaru", "stvbios", "stv",
		"megaplay", "megatech", "segasp", "chihiro", "triforce", "scsp",
		"airlbios", "f355bios", "hod2bios", "dc_boot", "dc_flash",
		"saturn_bios", "sega_101", "mpr-17933", "mpr-18811-mx", "mpr-19367",
		"segacd", "bios_cd_e", "bios_cd_u", "bios_cd_j",
		"eu_mcd1_9210", "us_scd1_9210", "jp_mcd1_9112",
		"eu_mcd2_9306", "us_scd2_9306", "jp_mcd2_9303",

		// Capcom / Sony / ZN
		"cpzn1", "cpzn2", "qsound", "cchip", "cvs", "psx", "atpsx",
		"scph1000", "scph1001", "scph1002", "scph3000", "scph5000",
		"scph5500", "scph5501", "scph5502", "scph7000", "scph7001",
		"scph7002", "scph7502", "scph9002", "scph101",

		// Namco
		"sys246", "sys256", "sys10", "sys11", "sys12", "sys21", "sys22", "sys23",
		"namcos1", "namcos2", "namcos12", "namcos22", "namcos23",
		"s11", "s12", "s21", "s22",
		"coh3002t", "coh1000t", "coh1001l", "coh1002m", "coh1002e", "coh3002e",
		"namcoc75", "namcoc65", "namcoc70", "namcoc68", "namcoc69",
		"galgbios",

		// Konami
		"konamigv", "konamigx", "sys573", "kviper",

		// Taito
		"taitofx1", "taito_gn", "taitogn",

		// IGS / Kaneko / Outros Arcade
		"pgm", "pgm2", "skns", "decocass", "macs", "macsbios", "mac2bios",
		"vmetal", "laserbas", "ar_bios", "crysking", "crysbios", "alg_bios",
		"aleck64", "isgsm", "midssio", "ym2608",
		"cd32", "cdi", "cdtv", "cdibios",

		// Nintendo
		"nss", "playch10", "sfcbox", "disksys", "fdsbios",
		"bsx", "satellaview", "sufami",
		"gba_bios", "gb_bios", "gbc_bios",

		// NEC / Outros
		"pcfxga", "pce_cd", "syscard1", "syscard2", "syscard3",

		// Vintage
		"channelf", "adam", "coleco", "astrocde", "crvision", "arcadia", "lynxbios",

		// Genérico
		"bios",

		0
	};

	for (int i = 0; bios_table[i] != 0; ++i) {
		if (lower == bios_table[i])
			return true;
	}

	if (lower.find("[bios]") != string::npos || lower.find("(bios)") != string::npos)
		return true;

	if (lower.length() >= 5) {
		if (lower.compare(0, 5, "bios_") == 0 || lower.compare(0, 5, "bios-") == 0)
			return true;
		if (lower.compare(lower.length() - 5, 5, "_bios") == 0 || lower.compare(lower.length() - 5, 5, "-bios") == 0)
			return true;
	}

	if (lower.length() >= 5 && lower.length() <= 12) {
		if (lower.compare(lower.length() - 4, 4, "bios") == 0)
			return true;
	}

	return false;
}

bool is_bios_description(const string& raw_desc)
{
	if (raw_desc.empty())
		return false;

	string lower;
	lower.reserve(raw_desc.length());
	for (size_t i = 0; i < raw_desc.length(); ++i) {
		lower += (char)tolower((unsigned char)raw_desc[i]);
	}

	if (lower.find("#bios") != string::npos)
		return true;
	if (lower.find("[bios]") != string::npos)
		return true;
	if (lower.find("(bios") != string::npos)
		return true;
	if (lower == "bios")
		return true;

	if (lower.length() >= 5 && lower.compare(lower.length() - 5, 5, " bios") == 0)
		return true;
	if (lower.length() >= 7 && lower.compare(lower.length() - 7, 7, " (bios)") == 0)
		return true;
	if (lower.length() >= 7 && lower.compare(lower.length() - 7, 7, " [bios]") == 0)
		return true;

	return false;
}

bool is_bios_game(const game& g)
{
	// Itens do menu de sistemas (MENU_SYSTEMS) representam os emuladores/sistemas, NUNCA são BIOS!
	if (g.emulator_get() && (g.emulator_get()->user_name_get() == "MENU_SYSTEMS" || g.emulator_get()->type_get() == "systems"))
		return false;

	if (g.flag_get(emulator::flag_derived_resource))
		return true;
	if (is_bios_name(g.name_without_emulator_get()))
		return true;
	if (is_bios_description(g.description_get()))
		return true;
	if (is_bios_description(g.description_tree_get()))
		return true;
	return false;
}

bool emulator::filter(const game& g) const
{
	if (exclude_missing_effective == exclude && !g.present_tree_get())
		return false;
	if (exclude_missing_effective == exclude_not && g.present_tree_get())
		return false;
	if (is_bios_game(g))
		return false;
	return true;
}

void emulator::cache(const game_set& gar, const game& g) const
{
}

merge_t emulator::emulator_merge_get(merge_t default_merge) const
{
	if (config_get().merge_has())
		return config_get().merge_get();
	else
		return default_merge;
}

bool emulator::is_present() const
{
	if (user_exe_path.length() == 0)
		return false;
	if (access(cpath_export(config_exe_path_get()), X_OK)!=0)
		return false;
	return true;
}

bool emulator::is_empty() const
{
	return !has_atleastarom;
}

bool emulator::is_runnable() const
{
	return true;
}

bool emulator::is_system_cmd() const
{
	string dir = emu_tolower(file_dir(config_exe_path_get()));
	string exe = emu_tolower(file_file(config_exe_path_get()));
	string uexe = emu_tolower(user_exe_path);

	if (exe == "cmd.exe" || exe == "cmd" || uexe == "cmd.exe" || uexe == "cmd")
		return true;

	if (dir.find("/system32") != string::npos || dir.find("\\system32") != string::npos ||
	    dir.find("/syswow64") != string::npos || dir.find("\\syswow64") != string::npos)
		return true;

	return false;
}

string emulator::exe_dir_get() const
{
	if (is_system_cmd()) {
		string fake_dir = slash_add(dir_cwd()) + "Emuladores/" + user_name_get();
		return slash_remove(fake_dir);
	}

	string dir = file_dir(config_exe_path_get());
	if (dir.length() == 1 && dir[0]=='/')
		return dir;
	else
		return slash_remove(dir);
}

void emulator::scan_game(const game_set& gar, const string& path, const string& game_name)
{
	game_set::const_iterator i = gar.find(game(game_name));
	if (i!=gar.end()) {
		has_atleastarom = true;
		i->rom_zip_set_insert(path);
	}
}

void emulator::scan_dir(const game_set& gar, const string& dir, bool quiet)
{
	DIR* d = opendir(cpath_export(dir));
	if (!d) {
		if (!quiet)
			target_err("Error in '%s' opening roms directory '%s'.\n", user_name_get().c_str(), cpath_export(dir));
		return;
	}
	struct dirent* dd;
	while ((dd = readdir(d))!=0) {
		string file = file_import(dd->d_name);
		if (file_ext(file) == ".zip" || file_ext(file) == ".7z") {
			scan_game(gar, dir + "/" + file, user_name_get() + "/" + file_basename(file));
		}
	}
	closedir(d);
}

void emulator::scan_dirlist(const game_set& gar, const string& dirlist, bool quiet)
{
	unsigned i = 0;
	while (i<dirlist.length()) {
		int end = dirlist.find(':', i);
		if (end == string::npos) {
			scan_dir(gar, string(dirlist, i), quiet);
			i = dirlist.size();
		} else {
			scan_dir(gar, string(dirlist, i, end-i), quiet);
			i = end + 1;
		}
	}
}

void emulator::load_dir(game_set& gar, const string& dir, const string& filterlist, bool quiet)
{
	log_std(("load_dir: dir='%s' filterlist='%s'\n",
		cpath_export(dir), filterlist.c_str()));

	DIR* d = opendir(cpath_export(dir));
	if (!d) {
		if (!quiet)
			target_err("Error in '%s' opening roms directory '%s'.\n",
				user_name_get().c_str(), cpath_export(dir));
		return;
	}

	bool dir_only = false;
	{
		int i = 0;
		while (i < (int)filterlist.length()) {
			int end = filterlist.find(':', i);
			string filter_text;
			if (end == (int)string::npos) {
				filter_text = string(filterlist, i);
				i = filterlist.size();
			} else {
				filter_text = string(filterlist, i, end - i);
				i = end + 1;
			}
			while (filter_text.length() && isspace((unsigned char)filter_text[0]))
				filter_text.erase(0, 1);
			while (filter_text.length() && isspace((unsigned char)filter_text[filter_text.length()-1]))
				filter_text.erase(filter_text.length()-1, 1);

			if (case_equal(filter_text, "<DIR>")) {
				dir_only = true;
				break;
			}
		}
	}
	log_std(("load_dir: dir_only=%d\n", (int)dir_only));

	struct dirent* dd;
	while ((dd = readdir(d)) != 0) {
		string file = file_import(dd->d_name);

		if (file == "." || file == "..")
			continue;

		if (dir_only) {
			string path = dir + "/" + file;
			struct stat st;
			if (stat(cpath_export(path), &st) != 0) {
				log_std(("load_dir: stat falhou '%s'\n", cpath_export(path)));
				continue;
			}
			if (!S_ISDIR(st.st_mode)) {
				log_std(("load_dir: ignorando (nao pasta) '%s'\n", file.c_str()));
				continue;
			}
			if (case_equal(file, "media")) {
				log_std(("load_dir: ignorando pasta 'media'\n"));
				continue;
			}

			string game_name = user_name_get() + "/" + file;
			log_std(("load_dir: + pasta '%s' -> '%s'\n",
				cpath_export(path), game_name.c_str()));

			game g;
			g.name_set(game_name);
			g.auto_description_set(case_auto(file));
			g.rom_zip_set_insert(path);
			g.emulator_set(this);
			g.size_set(0);
			if (is_bios_name(file))
				g.flag_set(true, flag_derived_resource);
			gar.insert(g);
		} else {
			if (is_globlist(file, filterlist)) {
				string path = dir + "/" + file;
				struct stat st;
				if (stat(cpath_export(path), &st) == 0) {
					if (!S_ISDIR(st.st_mode)) {
						string basename = file_basename(file);
						string game_name = user_name_get() + "/" + basename;
						game g;
						g.name_set(game_name);
						g.auto_description_set(case_auto(file_basename(dd->d_name)));
						g.rom_zip_set_insert(path);
						g.emulator_set(this);
						g.size_set(st.st_size);
						if (is_bios_name(basename))
							g.flag_set(true, flag_derived_resource);
						gar.insert(g);
					}
				}
			}
		}
	}
	closedir(d);
}

void emulator::load_dirlist(game_set& gar, const string& dirlist, const string& filterlist, bool quiet)
{
	unsigned i = 0;
	while (i<dirlist.length()) {
		int end = dirlist.find(':', i);
		if (end == string::npos) {
			load_dir(gar, string(dirlist, i), filterlist, quiet);
			i = dirlist.size();
		} else {
			load_dir(gar, string(dirlist, i, end-i), filterlist, quiet);
			i = end + 1;
		}
	}
}

bool emulator::run_process(time_t& duration, const string& dir, int argc, const char** argv, bool ignore_error) const
{
	time_t start, stop;
	string olddir = dir_cwd();
	log_std(("menu: cwd '%s'\n", cpath_export(olddir)));

#ifdef USE_CHDIR_BEFORE_RUN
	log_std(("menu: chdir '%s'\n", cpath_export(dir)));
	if (chdir(cpath_export(dir))!=0) {
		log_std(("menu: run error chdir '%s'\n", cpath_export(dir)));
		return false;
	}
#endif

	string executablePath = argv[0];
	string executableName = executablePath;

	size_t lastSlash = executablePath.find_last_of("/\\");
	if (lastSlash != string::npos) {
		executableName = executablePath.substr(lastSlash + 1);
	}

	log_std(("menu: executable name: '%s' (full path: '%s')\n", executableName.c_str(), executablePath.c_str()));

	ostringstream cmdline;
	for(int i=0;i<argc;++i) {
		if (i!=0)
			cmdline << " ";
		if (strchr(argv[i], ' ')) {
			cmdline << "\"";
			cmdline << argv[i];
			cmdline << "\"";
		} else {
			cmdline << argv[i];
		}
	}
	log_std(("menu: run '%s'\n", cmdline.str().c_str()));

	string resultado = cmdline.str();
	ostringstream LINHAS_DE_COMANDO;
	LINHAS_DE_COMANDO << resultado;
	string pegar_linhas_de_comando = LINHAS_DE_COMANDO.str();
	LPTSTR linhas_de_comando = new TCHAR[pegar_linhas_de_comando.size() + 1];
#if defined(_UNICODE) || defined(UNICODE)
	// Wide char version
	wcscpy(linhas_de_comando, pegar_linhas_de_comando.c_str());
#else
	// ANSI version
	strcpy(linhas_de_comando, pegar_linhas_de_comando.c_str());
#endif

	LPSTR emuladorPath = linhas_de_comando;

	STARTUPINFO si;
	memset(&si, 0, sizeof(si));
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi;

	// Quando o executavel e' o CMD (ou algo em system32/syswow64) a janela do
	// prompt nao deve aparecer. CREATE_NO_WINDOW so afeta aplicativos de console:
	// o cmd.exe e seus filhos de console rodam sem janela, e programas graficos
	// (inclusive os jogos chamados por .bat/.cmd) abrem a janela normalmente.
	DWORD creation_flags = 0;
	if (is_system_cmd())
		creation_flags |= CREATE_NO_WINDOW;

	start = time(0);

	LPCSTR lpCurrentDirectory = NULL;
	string dir_exported;
	if (!dir.empty() && access(cpath_export(dir), F_OK) == 0) {
		dir_exported = cpath_export(dir);
		lpCurrentDirectory = dir_exported.c_str();
	}

	if (!CreateProcess(NULL, emuladorPath, NULL, NULL, FALSE, creation_flags, NULL, lpCurrentDirectory, &si, &pi)) {
		DWORD err = GetLastError();
		log_std(("menu: run error CreateProcess '%s' (error %u)\n", cmdline.str().c_str(), (unsigned)err));
		if (chdir(cpath_export(olddir)) != 0) {
			log_std(("ERROR:menu: chdir '%s' failed\n", cpath_export(olddir)));
		}
		delete[] linhas_de_comando;
		return false;
	}

	{
		const unsigned* seq = event_sequence_get(EVENT_HOTKEY_EXIT);
		log_std(("RC: evento 'fechar_jogo' %s\n", seq ? "carregado" : "NAO DEFINIDO"));
	}

	bool sendboton=true;

	while (true) {
		DWORD exitCode;
		if (!GetExitCodeProcess(pi.hProcess, &exitCode) || exitCode != STILL_ACTIVE) {
			break;
		}

		if (event_is_active(EVENT_HOTKEY_EXIT)) {
			log_std(("RC: hotkey 'fechar_jogo' detectado - fechando processo\n"));

			HWND hForeground = GetForegroundWindow();
			if (hForeground != NULL) {
				char fgTitle[256];
				GetWindowTextA(hForeground, fgTitle, sizeof(fgTitle));
				
				if (strstr(fgTitle, "AdvMenuPlus") == NULL && strstr(fgTitle, "AdvMenu") == NULL) {
					PostMessage(hForeground, WM_CLOSE, 0, 0);
					Sleep(500);
					
					if (IsWindow(hForeground)) {
						PostMessage(hForeground, WM_SYSCOMMAND, SC_CLOSE, 0);
					}
				}
			}

			KillProcessTree(pi.dwProcessId);

			break;
		}

		HWND hWnd = GetForegroundWindow();
        DWORD dwProcessId;
        GetWindowThreadProcessId(hWnd, &dwProcessId);
        char title[256];
        GetWindowText(hWnd, title, sizeof(title)); 

		if (sendboton)
        {
            if (strcmp(title, "UniPlayer 1.34") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_F11, false, false);
                sendboton = false;
            }
            else if (strcmp(title, "The TakeOver Configuration") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_RETURN, false, false);
                sendboton = false;
            }
            else if (strcmp(title, "????? ???????????????") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_RETURN, false, false);
                sendboton = false;
            }
            else if (strcmp(title, "Manhunt launcher") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_RETURN, false, false);
                sendboton = false;
            }
            else if (strcmp(title, "Continue") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_RETURN, false, false);
                sendboton = false;
            }
            else if (strcmp(title, "Subway Surf Configuration") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_RETURN, false, false);
                sendboton = false;
            }
            else if (strcmp(title, "Medal of Honor Pacific Assault(tm) Setup") == 0)
            {
                SendKeyToGameWindow(hWnd, VK_RETURN, false, false);
                sendboton = false;
            }
        }

		Sleep(5);
	}

	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);

	stop = time(0);
	if (stop - start > 8)
		duration = stop - start;
	else
		duration = 0;
	int_idle_time_reset();
	log_std(("menu: chdir '%s'\n", cpath_export(olddir)));
	if (chdir(cpath_export(olddir)) != 0) {
		log_std(("ERROR:menu: chdir '%s' failed\n", cpath_export(olddir)));
	}

	// Liberar memoria alocada para linha de comando
	delete[] linhas_de_comando;

	return true;
}

unsigned emulator::compile(const game& g, const char** argv, unsigned argc, const string& list, unsigned orientation) const
{
	int pos = 0;
	token_skip(list, pos, " \t");
	while (pos < list.length()) {
		string arg = token_get(list, pos, " \t");
		int ostart = arg.find("%o[");
		if (ostart != string::npos) {
			int opos = ostart + 3;
			string r0, r90, r180, r270;
			r0 = token_get(arg, opos, ",]");
			if (opos < arg.length() && arg[opos]==',')
				++opos;
			r90 = token_get(arg, opos, ",]");
			if (opos < arg.length() && arg[opos]==',')
				++opos;
			r180 = token_get(arg, opos, ",]");
			if (opos < arg.length() && arg[opos]==',')
				++opos;
			r270 = token_get(arg, opos, "]");
			if (opos < arg.length() && arg[opos]==']') {
				++opos;
				string o;
				switch (orientation) {
				case ADV_ORIENTATION_ROT0 : o = r0; break;
				case ADV_ORIENTATION_ROT90 : o = r90; break;
				case ADV_ORIENTATION_ROT180 : o = r180; break;
				case ADV_ORIENTATION_ROT270 : o = r270; break;
				}
				arg.erase(ostart, opos - ostart);
				arg.insert(ostart, o);
			}
		}
		arg = subs(arg, "%s", g.name_without_emulator_get());
		const path_container& pc = g.rom_zip_set_get();
		if (!pc.empty()) {
			string path = *pc.begin();
			arg = subs(arg, "%p", path_export(path));
			arg = subs(arg, "%f", path_export(file_file(path)));
			arg = subs(arg, "%d", path_export(file_dir(path)));
		}
		if (arg.length())
			argv[argc++] = strdup(arg.c_str());
		token_skip(list, pos, " \t");
	}
	return argc;
}

bool emulator::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	argv[argc++] = strdup(cpath_export(config_exe_path_get()));
	argc = compile(g, argv, argc, user_cmd_arg, orientation);
	argv[argc] = 0;
	time_t duration;

	string run_dir = exe_dir_get();
	const path_container& pc = g.rom_zip_set_get();
	if (!pc.empty()) {
		string game_file = *pc.begin();
		string ext = file_ext(game_file);
		if (is_system_cmd() || case_equal(ext, ".bat") || case_equal(ext, ".cmd")) {
			string gdir = file_dir(game_file);
			if (!gdir.empty() && access(cpath_export(gdir), F_OK) == 0) {
				run_dir = slash_remove(gdir);
			}
		}
	}

	bool ret = run_process(duration, run_dir, argc, argv, ignore_error);
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (ret)
		g.time_set(g.time_get() + duration);
	return ret;
}

unsigned emulator::preview_set(game_set& gar) const
{
	unsigned preview = 0;
	if (software_path_get().length()) {
		gar.preview_software_list_set(config_alts_path_get(), user_name_get(), &game::preview_snap_set_ifmissing, ".png", ".pcx");
		gar.preview_software_list_set(config_alts_path_get(), user_name_get(), &game::preview_clip_set_ifmissing, ".mp4", "");
		gar.preview_software_list_set(config_alts_path_get(), user_name_get(), &game::preview_sound_set_ifmissing, ".mp3", ".wav");
	}
	gar.preview_list_set(config_alts_path_get(), user_name_get(), &game::preview_snap_set_ifmissing, ".png", ".pcx");
	gar.preview_list_set(config_alts_path_get(), user_name_get(), &game::preview_clip_set_ifmissing, ".mp4", "");
	gar.preview_list_set(config_alts_path_get(), user_name_get(), &game::preview_sound_set_ifmissing, ".mp3", ".wav");
	if (gar.preview_list_set(config_icon_path_get(), user_name_get(), &game::preview_icon_set_ifmissing, ".ico", ""))
		preview |= preview_icon;
	if (gar.preview_list_set(config_flyer_path_get(), user_name_get(), &game::preview_flyer_set_ifmissing, ".png", ".pcx"))
		preview |= preview_flyer;
	if (gar.preview_list_set(config_cabinet_path_get(), user_name_get(), &game::preview_cabinet_set_ifmissing, ".png", ".pcx"))
		preview |= preview_cabinet;
	if (gar.preview_list_set(config_marquee_path_get(), user_name_get(), &game::preview_marquee_set_ifmissing, ".png", ".pcx"))
		preview |= preview_marquee;
	if (gar.preview_list_set(config_title_path_get(), user_name_get(), &game::preview_title_set_ifmissing, ".png", ".pcx"))
		preview |= preview_title;
	return preview;
}

void emulator::update(const game& g) const
{
	if (!g.preview_software_list_set(config_alts_path_get(), &game::preview_snap_set, ".png", ".pcx")
		&& !g.preview_list_set(config_alts_path_get(), &game::preview_snap_set, ".png", ".pcx"))
		g.preview_snap_set(resource());
	if (!g.preview_software_list_set(config_alts_path_get(), &game::preview_clip_set, ".mp4", "")
		&& !g.preview_list_set(config_alts_path_get(), &game::preview_clip_set, ".mp4", ""))
		g.preview_clip_set(resource());
	if (!g.preview_software_list_set(config_alts_path_get(), &game::preview_sound_set, ".mp3", ".wav")
		&& !g.preview_list_set(config_alts_path_get(), &game::preview_sound_set, ".mp3", ".wav"))
		g.preview_sound_set(resource());
}

bool emulator::validate_config_file(const string& file) const
{
	if (access(cpath_export(file), F_OK) != 0) {
		target_err("Error opening the '%s' configuration file '%s'. It doesn't exist.\n", user_name_get().c_str(), cpath_export(file));
		return false;
	}
	if (access(cpath_export(file), R_OK) != 0) {
		target_err("Error opening the '%s' configuration file '%s'. It isn't readable.\n", user_name_get().c_str(), cpath_export(file));
		return false;
	}
	return true;
}

bool emulator::clean_xml(const string& xml_dir, const game_set& gar)
{
	return true;
}

bool emulator::update_xml(const string& xml_dir)
{
	return true;
}

mame_info::mame_info(const string& Aname, const string& Aexe_path, const string& Acmd_arg) :
	emulator(Aname, Aexe_path, Acmd_arg) {
	exclude_clone_orig = exclude;
	exclude_bad_orig = exclude;
	exclude_vector_orig = include;
	exclude_vertical_orig = include;
}

mame_info::~mame_info() {
}

void mame_info::attrib_load()
{
	emulator::attrib_load();
	exclude_clone_effective = exclude_clone_orig;
	exclude_bad_effective = exclude_bad_orig;
	exclude_vector_effective = exclude_vector_orig;
	exclude_vertical_effective = exclude_vertical_orig;
}

void mame_info::attrib_save()
{
	emulator::attrib_save();
	exclude_clone_orig = exclude_clone_effective;
	exclude_bad_orig = exclude_bad_effective;
	exclude_vector_orig = exclude_vector_effective;
	exclude_vertical_orig = exclude_vertical_effective;
}

bool mame_info::attrib_set(const string& value0, const string& value1)
{
	if (emulator::attrib_set(value0, value1))
		return true;
	if (value0 == "clone") {
		if (!tristate(exclude_clone_orig, value1))
			return false;
	} else if (value0 == "bad") {
		if (!tristate(exclude_bad_orig, value1))
			return false;
	} else if (value0 == "vector") {
		if (!tristate(exclude_vector_orig, value1))
			return false;
	} else if (value0 == "vertical") {
		if (!tristate(exclude_vertical_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void mame_info::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	emulator::attrib_get(config_context, section, tag);
	conf_string_set(config_context, section, tag, attrib_compile("clone", tristate(exclude_clone_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("bad", tristate(exclude_bad_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("vector", tristate(exclude_vector_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("vertical", tristate(exclude_vertical_orig)).c_str());
}

bool mame_info::filter(const game& g) const
{
	if (!emulator::filter(g))
		return false;
	const game& bios = g.bios_get();
	if (!g.software_get()) {
		if (exclude_clone_effective == exclude && bios.parent_get()!=0)
			return false;
	}
	if (exclude_clone_effective == exclude_not && bios.parent_get()==0)
		return false;
	bool good;
	if (exclude_clone_effective == exclude)
		good = bios.play_best_get() != play_preliminary;
	else
		good = bios.play_get() != play_preliminary;
	if (exclude_bad_effective == exclude && !good)
		return false;
	if (exclude_bad_effective == exclude_not && good)
		return false;
	if (exclude_vector_effective == exclude && bios.flag_get(flag_derived_vector))
		return false;
	if (exclude_vector_effective == exclude_not && !bios.flag_get(flag_derived_vector))
		return false;
	if (exclude_vertical_effective == exclude && bios.flag_get(flag_derived_vertical))
		return false;
	if (exclude_vertical_effective == exclude_not && !bios.flag_get(flag_derived_vertical))
		return false;
	if (g.flag_get(flag_derived_resource))
		return false;
	return true;
}

void mame_info::cache(const game_set& gar, const game& g) const
{
	emulator::cache(gar, g);
}

bool mame_info::tree_get() const
{
	return exclude_clone_effective == exclude;
}

bool mame_info::load_info(game_set& gar)
{
	info_t token = info_token_get();
	while (token!=info_eof) {
		if (token != info_symbol) return false;
		bool isresource = strcmp(info_text_get(), "resource")==0;
		bool isgame = strcmp(info_text_get(), "game")==0 || strcmp(info_text_get(), "machine")==0;
		if (isgame || isresource) {
			if (info_token_get() != info_open) return false;
			game g;
			g.emulator_set(this);
			g.flag_set(isresource, flag_derived_resource);
			token = info_token_get();
			while (token != info_close) {
				if (token != info_symbol)
					return false;
				if (strcmp(info_text_get(), "name")==0) {
					info_t nt = info_token_get();
					if (nt != info_symbol && nt != info_string) return false;
					g.name_set(user_name_get() + "/" + info_text_get());
				} else if (strcmp(info_text_get(), "description")==0) {
					if (info_token_get() != info_string) return false;
					g.auto_description_set(normalize_menu_string(info_text_get()));
				} else if (strcmp(info_text_get(), "manufacturer")==0) {
					if (info_token_get() != info_string) return false;
					g.manufacturer_set(info_text_get());
				} else if (strcmp(info_text_get(), "year")==0) {
					info_t yt = info_token_get();
					if (yt != info_symbol && yt != info_string) return false;
					g.year_set(info_text_get());
				} else if (strcmp(info_text_get(), "cloneof")==0) {
					info_t ct = info_token_get();
					if (ct != info_symbol && ct != info_string) return false;
					g.cloneof_set(user_name_get() + "/" + info_text_get());
				} else if (strcmp(info_text_get(), "romof")==0) {
					if (info_token_get() != info_symbol) return false;
					g.romof_set(user_name_get() + "/" + info_text_get());
				} else if (strcmp(info_text_get(), "driver")==0) {
					if (info_token_get() != info_open)  return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "status")==0) {
							if (info_token_get() != info_symbol) return false;
							if (strcmp(info_text_get(), "preliminary")==0)
								g.play_set(play_preliminary);
							if (strcmp(info_text_get(), "imperfect")==0 && g.play_get() < play_imperfect)
								g.play_set(play_imperfect);
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
				} else if (strcmp(info_text_get(), "video")==0)  {
					if (info_token_get() != info_open)  return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "screen")==0) {
							if (info_token_get() != info_symbol) return false;
							g.flag_set(strcmp(info_text_get(), "vector") == 0, flag_derived_vector);
						} else if (strcmp(info_text_get(), "orientation")==0) {
							if (info_token_get() != info_symbol) return false;
							g.flag_set(strcmp(info_text_get(), "vertical") == 0, flag_derived_vertical);
						} else if (strcmp(info_text_get(), "x")==0) {
							if (info_token_get() != info_symbol) return false;
							g.sizex_set(atoi(info_text_get()));
						} else if (strcmp(info_text_get(), "y")==0) {
							if (info_token_get() != info_symbol) return false;
							g.sizey_set(atoi(info_text_get()));
						} else if (strcmp(info_text_get(), "aspectx")==0) {
							if (info_token_get() != info_symbol) return false;
							g.aspectx_set(atoi(info_text_get()));
						} else if (strcmp(info_text_get(), "aspecty")==0) {
							if (info_token_get() != info_symbol) return false;
							g.aspecty_set(atoi(info_text_get()));
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
				} else if (strcmp(info_text_get(), "rom")==0) {
					unsigned size = 0;
					bool merge = false;
					if (info_token_get() != info_open) return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "size")==0) {
							if (info_token_get() != info_symbol) return false;
							size = atoi(info_text_get());
						} else if (strcmp(info_text_get(), "merge")==0) {
							if (info_token_get() != info_symbol) return false;
							merge = true;
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
					if (!merge)
						g.size_set(g.size_get() + size);
				} else if (strcmp(info_text_get(), "device")==0) {
					machinedevice dev;
					if (info_token_get() != info_open) return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "ext")==0) {
							if (info_token_get() != info_string) return false;
							dev.ext_bag.insert(dev.ext_bag.end(), string(info_text_get()));
						} else if (strcmp(info_text_get(), "name")==0) {
							if (info_token_get() != info_string) return false;
							dev.name = string(info_text_get());
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
					g.machinedevice_bag_get().insert(g.machinedevice_bag_get().end(), dev);
				} else {
					if (info_skip_value() == info_error) return false;
				}
				token = info_token_get();
			}
			gar.insert(g);
		} else {
			if (info_skip_value() == info_error)
				return false;
		}
		token = info_token_get();
	}
	return true;
}

extern "C" int info_ext_get(void* _arg)
{
	istream* arg = static_cast<istream*>(_arg);
	return arg->get();
}

extern "C" void info_ext_unget(void* _arg, char c)
{
	istream* arg = static_cast<istream*>(_arg);
	arg->putback(c);
}

bool mame_info::is_update_xml(const string& xml_dir)
{
	struct stat st_xml;
	struct stat st_mame;
	int err_xml;
	int err_exe;
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".xml").c_str())), dir_cwd());
	err_xml = stat(cpath_export(xml_file), &st_xml);
	err_exe = stat(cpath_export(config_exe_path_get()), &st_mame);
	if (err_exe==0
		&& (err_xml!=0 || st_xml.st_mtime < st_mame.st_mtime || st_xml.st_size == 0)
		&& (err_xml!=0 || access(cpath_export(xml_file), W_OK)==0)
	) {
		return false;
	} else {
		return true;
	}
}

bool mame_info::update_xml(const string& xml_dir)
{
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".xml").c_str())), dir_cwd());
	target_out("Updating the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	argv[argc++] = strdup(cpath_export(config_exe_path_get()));
	argv[argc++] = strdup("-listxml");
	argv[argc] = 0;
	int r = target_spawn_redirect(argv[0], argv, cpath_export(xml_file));
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (!spawn_check(r, false)) {
		remove(cpath_export(xml_file));
		return false;
	}
	return true;
}

bool mame_info::load_game_xml(const string& xml_dir, game_set& gar)
{
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".xml").c_str())), dir_cwd());
	ifstream f(cpath_export(xml_file), ios::in | ios::binary);
	if (!f) {
		target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
		target_err("Try running manually the command: '%s -listxml > %s'.\n", user_exe_path.c_str(), cpath_export(xml_file));
		return false;
	}
	if (!load_xml(f, gar)) {
		f.close();
		target_err("Error reading the '%s' information from file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
		return false;
	}
	f.close();
	return true;
}

bool mame_info::is_present_info(const string& xml_dir)
{
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".lst").c_str())), dir_cwd());
	return access(cpath_export(info_file), R_OK) == 0;
}

bool mame_info::is_present_xml(const string& xml_dir)
{
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".xml").c_str())), dir_cwd());
	return access(cpath_export(xml_file), R_OK) == 0;
}

bool mame_info::is_update_info(const string& xml_dir)
{
	struct stat st_info;
	struct stat st_mame;
	int err_info;
	int err_exe;
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".lst").c_str())), dir_cwd());
	err_info = stat(cpath_export(info_file), &st_info);
	err_exe = stat(cpath_export(config_exe_path_get()), &st_mame);
	if (err_exe==0
		&& (err_info!=0 || st_info.st_mtime < st_mame.st_mtime || st_info.st_size == 0)
		&& (err_info!=0 || access(cpath_export(info_file), W_OK)==0)
	) {
		return false;
	} else {
		return true;
	}
}

bool mame_info::update_info(const string& xml_dir)
{
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".lst").c_str())), dir_cwd());
	target_out("Updating the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(info_file));
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	argv[argc++] = strdup(cpath_export(config_exe_path_get()));
	argv[argc++] = strdup("-listinfo");
	argv[argc] = 0;
	int r = target_spawn_redirect(argv[0], argv, cpath_export(info_file));
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (!spawn_check(r, false)) {
		remove(cpath_export(info_file));
		return false;
	}
	return true;
}

bool mame_info::load_game_info(const string& xml_dir, game_set& gar)
{
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".lst").c_str())), dir_cwd());
	ifstream f(cpath_export(info_file), ios::in | ios::binary);
	if (!f) {
		target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(info_file));
		target_err("Try running manually the command: '%s -listinfo > %s'.\n", user_exe_path.c_str(), cpath_export(info_file));
		return false;
	}
	info_init(info_ext_get, info_ext_unget, &f);
	if (!load_info(gar)) {
		info_done();
		f.close();
		target_err("Error reading the '%s' information from file '%s' at row %d column %d.\n", user_name_get().c_str(), cpath_export(info_file), info_row_get()+1, info_col_get()+1);
		return false;
	}
	info_done();
	f.close();
	return true;
}

bool mame_info::load_game(const string& xml_dir, game_set& gar, bool quiet)
{
	if (file_ext(config_exe_path_get()) == ".bat") {
		if (is_present_xml(xml_dir)) {
			return load_game_xml(xml_dir, gar);
		}
		if (is_present_info(xml_dir)) {
			return load_game_info(xml_dir, gar);
		}
		target_err("Impossible to generate the '%s' information file with a BAT file.\n", user_name_get().c_str());
	} else {
		if (is_update_xml(xml_dir)) {
			return load_game_xml(xml_dir, gar);
		}
		if (is_update_info(xml_dir)) {
			return load_game_info(xml_dir, gar);
		}
		if (update_xml(xml_dir)) {
			if (load_game_xml(xml_dir, gar))
				return clean_xml(xml_dir, gar);
			return false;
		}
		if (update_info(xml_dir)) {
			return load_game_info(xml_dir, gar);
		}
		target_err("Error generating the '%s' information file with -listxml and -listinfo.\n", user_name_get().c_str());
	}
	return false;
}

void mame_info::update(const game& g) const
{
	emulator::update(g);
}

mame_mame::mame_mame(const string& Aname, const string& Aexe_path, const string& Acmd_arg, bool Asupport_difficulty, bool Asupport_attenuation)
	: mame_info(Aname, Aexe_path, Acmd_arg)
{
	support_difficulty = Asupport_difficulty;
	support_attenuation = Asupport_attenuation;
	exclude_system_orig = exclude;
	exclude_softwarelist_orig = include;
	exclude_neogeo_orig = include;
	exclude_chd_orig = include;
	exclude_deco_orig = exclude;
	exclude_playchoice_orig = exclude;
	exclude_mechanical_orig = exclude;
	exclude_mahjong_orig = exclude;
	exclude_beatmania_orig = exclude;
	exclude_pokercasino_orig = exclude;
	exclude_quiztrivial_orig = exclude;
	exclude_golfdarfish_orig = exclude;
}

mame_mame::~mame_mame() {
}

int mame_mame::attrib_run(int x, int y)
{
	choice_bag ch;
	if (type_get() == "mame" || type_get() == "sdlmame") {
		ch.insert(ch.end(), choice("Arcade or System", " Only\tArcade", " Only\tSystem", exclude_system_effective, 0));
		ch.insert(ch.end(), choice("Software List", exclude_softwarelist_effective, 0));
		ch.insert_line();
	}
	ch.insert(ch.end(), choice("Present or Missing", " Only\tPresent", " Only\tMissing", exclude_missing_effective, 0));
	ch.insert(ch.end(), choice("Working or Preliminary", " Only\tWorking", " Only\tPreliminary", exclude_bad_effective, 0));
	ch.insert(ch.end(), choice("Parent or Clone", " Only\tParent", " Only\tClone", exclude_clone_effective, 0));
	ch.insert(ch.end(), choice("Any Screen Type", " Only\tScreen Raster", " Only\tScreen Vector", exclude_vector_effective, 0));
	ch.insert(ch.end(), choice("Any Orientation", " Only\tHorizontal", " Only\tVertical", exclude_vertical_effective, 0));
	ch.insert(ch.end(), choice("Neogeo", exclude_neogeo_effective, 0));
	ch.insert(ch.end(), choice("Disk (CHD, ...)", exclude_chd_effective, 0));
	ch.insert(ch.end(), choice("Cassette", exclude_deco_effective, 0));
	ch.insert(ch.end(), choice("PlayChoice-10", exclude_playchoice_effective, 0));
	if (type_get() == "mame" || type_get() == "sdlmame") {
		ch.insert(ch.end(), choice("Mechanical", exclude_mechanical_effective, 0));
		ch.insert(ch.end(), choice("Mahjongs", exclude_mahjong_effective, 0));
	}
	ch.insert(ch.end(), choice("Beatmania", exclude_beatmania_effective, 0));
	ch.insert(ch.end(), choice("Bets & Poker & Casino & Card & Jocker", exclude_pokercasino_effective, 0));
	ch.insert(ch.end(), choice("Quiz & Trivial", exclude_quiztrivial_effective, 0));
	ch.insert(ch.end(), choice("Golf & Darts & Fish", exclude_golfdarfish_effective, 0));
	choice_bag::iterator ic = ch.begin();
	int key = ch.run(" " + user_name_get() + " Filters", x, y, ATTRIB_CHOICE_DX, ic);
	if (key == EVENT_ENTER) {
		int i = 0;
		if (type_get() == "mame" || type_get() == "sdlmame") {
			exclude_system_effective = ch[i++].tristate_get();
			exclude_softwarelist_effective = ch[i++].tristate_get();
		}
		exclude_missing_effective = ch[i++].tristate_get();
		exclude_bad_effective = ch[i++].tristate_get();
		exclude_clone_effective = ch[i++].tristate_get();
		exclude_vector_effective = ch[i++].tristate_get();
		exclude_vertical_effective = ch[i++].tristate_get();
		exclude_neogeo_effective = ch[i++].tristate_get();
		exclude_chd_effective = ch[i++].tristate_get();
		exclude_deco_effective = ch[i++].tristate_get();
		exclude_playchoice_effective = ch[i++].tristate_get();
		if (type_get() == "mame" || type_get() == "sdlmame") {
			exclude_mechanical_effective = ch[i++].tristate_get();
			exclude_mahjong_effective = ch[i++].tristate_get();
		}
		exclude_beatmania_effective = ch[i++].tristate_get();
		exclude_pokercasino_effective = ch[i++].tristate_get();
		exclude_quiztrivial_effective = ch[i++].tristate_get();
		exclude_golfdarfish_effective = ch[i++].tristate_get();
	}
	return key;
}

void mame_mame::attrib_load()
{
	mame_info::attrib_load();
	if (type_get() == "mame" || type_get() == "sdlmame") {
		exclude_system_effective = exclude_system_orig;
		exclude_softwarelist_effective = exclude_softwarelist_orig;
	}
	exclude_neogeo_effective = exclude_neogeo_orig;
	exclude_chd_effective = exclude_chd_orig;
	exclude_deco_effective = exclude_deco_orig;
	exclude_playchoice_effective = exclude_playchoice_orig;
	if (type_get() == "mame" || type_get() == "sdlmame") {
		exclude_mechanical_effective = exclude_mechanical_orig;
		exclude_mahjong_effective = exclude_mahjong_orig;
	}
	exclude_beatmania_effective = exclude_beatmania_orig;
	exclude_pokercasino_effective = exclude_pokercasino_orig;
	exclude_quiztrivial_effective = exclude_quiztrivial_orig;
	exclude_golfdarfish_effective = exclude_golfdarfish_orig;
}

void mame_mame::attrib_save()
{
	mame_info::attrib_save();
	if (type_get() == "mame" || type_get() == "sdlmame") {
		exclude_system_orig = exclude_system_effective;
		exclude_softwarelist_orig = exclude_softwarelist_effective;
	}
	exclude_neogeo_orig = exclude_neogeo_effective;
	exclude_chd_orig = exclude_chd_effective;
	exclude_deco_orig = exclude_deco_effective;
	exclude_playchoice_orig = exclude_playchoice_effective;
	if (type_get() == "mame" || type_get() == "sdlmame") {
		exclude_mechanical_orig = exclude_mechanical_effective;
		exclude_mahjong_orig = exclude_mahjong_effective;
	}
	exclude_beatmania_orig = exclude_beatmania_effective;
	exclude_pokercasino_orig = exclude_pokercasino_effective;
	exclude_quiztrivial_orig = exclude_quiztrivial_effective;
	exclude_golfdarfish_orig = exclude_golfdarfish_effective;
}

bool mame_mame::attrib_set(const string& value0, const string& value1)
{
	if (mame_info::attrib_set(value0, value1))
		return true;
	if (value0 == "system") {
		if (!tristate(exclude_system_orig, value1))
 			return false;
	} else if (value0 == "softwarelist") {
		if (!tristate(exclude_softwarelist_orig, value1))
 			return false;
	} else if (value0 == "neogeo") {
		if (!tristate(exclude_neogeo_orig, value1))
			return false;
	} else if (value0 == "chd") {
		if (!tristate(exclude_chd_orig, value1))
			return false;
	} else if (value0 == "deco") {
		if (!tristate(exclude_deco_orig, value1))
			return false;
	} else if (value0 == "playchoice") {
		if (!tristate(exclude_playchoice_orig, value1))
			return false;
	} else if (value0 == "mechanical") {
		if (!tristate(exclude_mechanical_orig, value1))
			return false;
	} else if (value0 == "mahjong") {
		if (!tristate(exclude_mahjong_orig, value1))
			return false;
	} else if (value0 == "beatmania") {
		if (!tristate(exclude_beatmania_orig, value1))
			return false;
	} else if (value0 == "pokercasino") {
		if (!tristate(exclude_pokercasino_orig, value1))
			return false;
	} else if (value0 == "quiztrivial") {
		if (!tristate(exclude_quiztrivial_orig, value1))
			return false;
	} else if (value0 == "golfdarfish") {
		if (!tristate(exclude_golfdarfish_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void mame_mame::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	mame_info::attrib_get(config_context, section, tag);
	if (type_get() == "mame" || type_get() == "sdlmame") {
		conf_string_set(config_context, section, tag, attrib_compile("system", tristate(exclude_system_orig)).c_str());
		conf_string_set(config_context, section, tag, attrib_compile("softwarelist", tristate(exclude_softwarelist_orig)).c_str());
	}
	conf_string_set(config_context, section, tag, attrib_compile("neogeo", tristate(exclude_neogeo_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("chd", tristate(exclude_chd_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("deco", tristate(exclude_deco_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("playchoice", tristate(exclude_playchoice_orig)).c_str());
	if (type_get() == "mame" || type_get() == "sdlmame") {
		conf_string_set(config_context, section, tag, attrib_compile("mechanical", tristate(exclude_mechanical_orig)).c_str());
		conf_string_set(config_context, section, tag, attrib_compile("mahjong", tristate(exclude_mahjong_orig)).c_str());
	}
	conf_string_set(config_context, section, tag, attrib_compile("beatmania", tristate(exclude_beatmania_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("pokercasino", tristate(exclude_pokercasino_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("quiztrivial", tristate(exclude_quiztrivial_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("golfdarfish", tristate(exclude_golfdarfish_orig)).c_str());
}

bool mame_mame::filter(const game& g) const
{
	if (!mame_info::filter(g))
		return false;
	if (type_get() == "mame" || type_get() == "sdlmame") {
		if (exclude_system_effective == exclude && !g.flag_get(flag_derived_romarcade))
			return false;
		if (exclude_system_effective == exclude_not && g.flag_get(flag_derived_romarcade))
			return false;
		if (exclude_softwarelist_effective == exclude && g.flag_get(flag_derived_softwarelist))
			return false;
		if (exclude_softwarelist_effective == exclude_not && !g.flag_get(flag_derived_softwarelist))
			return false;
	}
	if (exclude_neogeo_effective == exclude && g.flag_get(flag_derived_neogeo))
		return false;
	if (exclude_neogeo_effective == exclude_not && !g.flag_get(flag_derived_neogeo))
		return false;
	if (exclude_chd_effective == exclude && g.flag_get(flag_derived_chd))
		return false;
	if (exclude_chd_effective == exclude_not && !g.flag_get(flag_derived_chd))
		return false;
	if (exclude_deco_effective == exclude && g.flag_get(flag_derived_deco))
		return false;
	if (exclude_deco_effective == exclude_not && !g.flag_get(flag_derived_deco))
		return false;
	if (exclude_playchoice_effective == exclude && g.flag_get(flag_derived_playchoice))
		return false;
	if (exclude_playchoice_effective == exclude_not && !g.flag_get(flag_derived_playchoice))
		return false;
	if (type_get() == "mame" || type_get() == "sdlmame") {
		if (exclude_mechanical_effective == exclude && g.flag_get(flag_derived_mechanical))
			return false;
		if (exclude_mechanical_effective == exclude_not && !g.flag_get(flag_derived_mechanical))
			return false;
		if (exclude_mahjong_effective == exclude && g.flag_get(flag_derived_mahjong))
			return false;
		if (exclude_mahjong_effective == exclude_not && !g.flag_get(flag_derived_mahjong))
			return false;
	}
	if (exclude_beatmania_effective == exclude && g.flag_get(flag_derived_beatmania))
		return false;
	if (exclude_beatmania_effective == exclude_not && !g.flag_get(flag_derived_beatmania))
		return false;
	if (exclude_pokercasino_effective == exclude && g.flag_get(flag_derived_pokercasino))
		return false;
	if (exclude_pokercasino_effective == exclude_not && !g.flag_get(flag_derived_pokercasino))
		return false;
	if (exclude_quiztrivial_effective == exclude && g.flag_get(flag_derived_quiztrivial))
		return false;
	if (exclude_quiztrivial_effective == exclude_not && !g.flag_get(flag_derived_quiztrivial))
		return false;
	if (exclude_golfdarfish_effective == exclude && g.flag_get(flag_derived_golfdarfish))
		return false;
	if (exclude_golfdarfish_effective == exclude_not && !g.flag_get(flag_derived_golfdarfish))
		return false;
	return true;
}

void mame_mame::cache(const game_set& gar, const game& g) const
{
	mame_info::cache(gar, g);
	const game& bios = g.bios_get();
	g.flag_set(gar.is_game_tag(bios.name_get(), "neogeo"), flag_derived_neogeo);
	g.flag_set(gar.is_game_tag(bios.name_get(), "decocass"), flag_derived_deco);
	g.flag_set(gar.is_game_tag(bios.name_get(), "playch10"), flag_derived_playchoice);
}

bool mame_mame::load_software(game_set&, bool quiet)
{
	return true;
}

bool mame_mame::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	argv[argc++] = strdup(cpath_export(config_exe_path_get()));
	argc = compile(g, argv, argc, "%s", orientation);
	if (support_difficulty && set_difficulty) {
		const char* opt;
		switch (difficulty) {
		case difficulty_easiest : opt = "easiest"; break;
		case difficulty_easy : opt = "easy"; break;
		case difficulty_medium : opt = "normal"; break;
		case difficulty_hard : opt = "hard"; break;
		case difficulty_hardest : opt = "hardest"; break;
		default:
			opt = 0;
			break;
		}
		if (opt) {
			argv[argc++] = strdup("-difficulty");
			argv[argc++] = strdup(opt);
		}
	}
	if (support_attenuation && set_attenuation) {
		if (attenuation < -40)
			attenuation = -40;
		if (attenuation > 0)
			attenuation = 0;
		argv[argc++] = strdup("-sound_volume");
		ostringstream att;
		att << attenuation;
		argv[argc++] = strdup(att.str().c_str());
	}
	argc = compile(g, argv, argc, user_cmd_arg, orientation);
	argv[argc] = 0;
	time_t duration;
	bool ret = run_process(duration, exe_dir_get(), argc, argv, ignore_error);
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (ret) {
		g.time_set(g.time_get() + duration);
		g.session_set(g.session_get() + 1);
	}
	return ret;
}

dmame::dmame(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mame(Aname, Aexe_path, Acmd_arg, false, false)
{
}

string dmame::type_get() const
{
	return "dmame";
}

bool dmame::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir = exe_dir_get();
	string config_file = slash_add(ref_dir) + "mame.cfg";
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "rompath");
	conf_string_register(context, "snap");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 0, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "directory", "rompath", &s)==0) {
		emu_rom_path = list_abs(list_import(s), ref_dir);
	} else {
		emu_rom_path = list_abs(list_import("roms"), ref_dir);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "directory", "snap", &s)==0) {
		emu_snap_path = list_abs(list_import(s), ref_dir);
	} else {
		emu_snap_path = list_abs(list_import("snap"), ref_dir);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	return true;
}

wmame::wmame(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mame(Aname, Aexe_path, Acmd_arg, false, false)
{
}

string wmame::type_get() const
{
	return "mame";
}

bool wmame::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir = exe_dir_get();
	string config_file = slash_add(ref_dir) + "mame.ini";
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "rompath");
	conf_string_register(context, "snapshot_directory");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "rompath", &s)==0) {
		emu_rom_path = list_abs(list_import(quotes_remove(s)), ref_dir);
	} else {
		emu_rom_path = list_abs(list_import("roms"), ref_dir);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "", "snapshot_directory", &s)==0) {
		emu_snap_path = list_abs(list_import(quotes_remove(s)), ref_dir);
	} else {
		emu_snap_path = list_abs(list_import("snap"), ref_dir);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	return true;
}

sdlmame::sdlmame(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mame(Aname, Aexe_path, Acmd_arg, false, false)
{
}

string sdlmame::type_get() const
{
	return "sdlmame";
}

string list_import_from_dos_forced(string s)
{
	for(int i=0;i<s.length();++i)
		if (s[i] == ';')
			s[i] = ':';
	return s;
}

bool sdlmame::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string home_dir;

#ifdef __WIN32__
	string ref_dir = exe_dir_get();
	home_dir = ref_dir;
	string config_file = slash_add(ref_dir) + "mame.ini";
#else
	char* home = getenv("HOME");
	if (!home || !*home) {
		target_err("Environment variable HOME not set.\n");
		return false;
	}
	home_dir = home;
	string ref_dir = slash_add(home) + ".mame";
	string config_file = path_import(slash_add(ref_dir) + "mame.ini");
#endif

	if (!validate_config_file(config_file)) {
		return false;
	}
	context = conf_init();
	conf_string_register(context, "rompath");
	conf_string_register(context, "snapshot_directory");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "rompath", &s)==0) {
		string replace = subs(quotes_remove(s), "$HOME", home_dir);
		emu_rom_path = list_abs(list_import_from_dos_forced(list_import(replace)), ref_dir);
	} else {
		emu_rom_path = list_abs(list_import_from_dos_forced(list_import("roms")), ref_dir);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "", "snapshot_directory", &s)==0) {
		string replace = subs(quotes_remove(s), "$HOME", home_dir);
		emu_snap_path = list_abs(list_import_from_dos_forced(list_import(replace)), ref_dir);
	} else {
		emu_snap_path = list_abs(list_import_from_dos_forced(list_import("snap")), ref_dir);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	return true;
}

advmame::advmame(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mame(Aname, Aexe_path, Acmd_arg, true, true)
{
}

string advmame::type_get() const
{
	return "advmame";
}

string list_importmultidir(const string& list, const string& ref)
{
	return list_import(file_config_list(list.c_str(), file_config_dir_multidir, ref.c_str()));
}

string list_importsingledir(const string& list, const string& ref)
{
	return list_import(file_config_list(list.c_str(), file_config_dir_singledir, ref.c_str()));
}

bool advmame::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir_os = cpath_export(exe_dir_get());
	string config_file = path_abs(path_import(file_config_file_home("advmame.rc")), exe_dir_get());
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "dir_rom");
	conf_string_register(context, "dir_snap");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "dir_rom", &s)==0) {
		emu_rom_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_rom_path = list_importmultidir("rom", ref_dir_os);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "", "dir_snap", &s)==0) {
		emu_snap_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_snap_path = list_importmultidir("snap", ref_dir_os);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_importmultidir(user_rom_path, ref_dir_os));
	config_alts_path = dir_cat(emu_snap_path, list_importmultidir(user_alts_path, ref_dir_os));
	config_icon_path = list_importmultidir(user_icon_path, ref_dir_os);
	config_flyer_path = list_importmultidir(user_flyer_path, ref_dir_os);
	config_cabinet_path = list_importmultidir(user_cabinet_path, ref_dir_os);
	config_marquee_path = list_importmultidir(user_marquee_path, ref_dir_os);
	config_title_path = list_importmultidir(user_title_path, ref_dir_os);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	return true;
}

advpac::advpac(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mame(Aname, Aexe_path, Acmd_arg, false, false)
{
}

string advpac::type_get() const
{
	return "advpac";
}

bool advpac::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir_os = cpath_export(exe_dir_get());
	string config_file = path_abs(path_import(file_config_file_home("advpac.rc")), exe_dir_get());
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "dir_rom");
	conf_string_register(context, "dir_snap");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "dir_rom", &s)==0) {
		emu_rom_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_rom_path = list_importmultidir("rom", ref_dir_os);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "", "dir_snap", &s)==0) {
		emu_snap_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_snap_path = list_importmultidir("snap", ref_dir_os);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_importmultidir(user_rom_path, ref_dir_os));
	config_alts_path = dir_cat(emu_snap_path, list_importmultidir(user_alts_path, ref_dir_os));
	config_icon_path = list_importmultidir(user_icon_path, ref_dir_os);
	config_flyer_path = list_importmultidir(user_flyer_path, ref_dir_os);
	config_cabinet_path = list_importmultidir(user_cabinet_path, ref_dir_os);
	config_marquee_path = list_importmultidir(user_marquee_path, ref_dir_os);
	config_title_path = list_importmultidir(user_title_path, ref_dir_os);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	return true;
}

mame_mess::mame_mess(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_info(Aname, Aexe_path, Acmd_arg)
{
	exclude_empty_orig = exclude;
}

mame_mess::~mame_mess() {
}

void mame_mess::attrib_load()
{
	mame_info::attrib_load();
	exclude_empty_effective = exclude_empty_orig;
}

void mame_mess::attrib_save()
{
	mame_info::attrib_save();
	exclude_empty_orig = exclude_empty_effective;
}

bool mame_mess::attrib_set(const string& value0, const string& value1)
{
	if (mame_info::attrib_set(value0, value1))
		return true;
	if (value0 == "empty") {
		if (!tristate(exclude_empty_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void mame_mess::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	mame_info::attrib_get(config_context, section, tag);
	conf_string_set(config_context, section, tag, attrib_compile("empty", tristate(exclude_empty_orig)).c_str());
}

bool mame_mess::filter(const game& g) const
{
	if (!mame_info::filter(g))
		return false;
	const game& bios = g.bios_get();
	if (!g.software_get()) {
		if (exclude_empty_effective == exclude && bios.size_get() == 0)
			return false;
		if (exclude_empty_effective == exclude_not && bios.size_get() != 0)
			return false;
	}
	return true;
}

int mame_mess::attrib_run(int x, int y)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("Present or Missing", " Only\tPresent", " Only\tMissing", exclude_missing_effective, 0));
	ch.insert(ch.end(), choice("Working or Preliminary", " Only\tWorking", " Only\tPreliminary", exclude_bad_effective, 0));
	ch.insert(ch.end(), choice("Parent or Clone", " Only\tParent", " Only\tClone", exclude_clone_effective, 0));
	ch.insert(ch.end(), choice("Any Screen Type", " Only\tScreen Raster", " Only\tScreen Vector", exclude_vector_effective, 0));
	ch.insert(ch.end(), choice("Any Orientation", " Only\tHorizontal", " Only\tVertical", exclude_vertical_effective, 0));
	ch.insert(ch.end(), choice("With BIOS or not", " Only\tWith BIOS", " Only\tWithout BIOS", exclude_empty_effective, 0));
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" " + user_name_get() + " Filters", x, y, ATTRIB_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		exclude_missing_effective = ch[0].tristate_get();
		exclude_bad_effective = ch[1].tristate_get();
		exclude_clone_effective = ch[2].tristate_get();
		exclude_vector_effective = ch[3].tristate_get();
		exclude_vertical_effective = ch[4].tristate_get();
		exclude_empty_effective = ch[5].tristate_get();
	}
	return key;
}

dmess::dmess(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mess(Aname, Aexe_path, Acmd_arg)
{
}

string dmess::type_get() const
{
	return "dmess";
}

bool dmess::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir = exe_dir_get();
	string config_file = slash_add(ref_dir) + "mess.cfg";
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "snap");
	conf_string_register(context, "biospath");
	conf_string_register(context, "softwarepath");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 0, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "directory", "biospath", &s)==0) {
		emu_rom_path = list_abs(list_import(s), ref_dir);
	} else {
		emu_rom_path = list_abs("bios", ref_dir);
	}
	if (conf_string_section_get(context, "directory", "softwarepath", &s)==0) {
		emu_software_path = list_abs(list_import(s), ref_dir);
	} else {
		emu_software_path = list_abs("software", ref_dir);
	}
	if (conf_string_section_get(context, "directory", "snap", &s)==0) {
		emu_snap_path = list_abs(list_import(s), ref_dir);
	} else {
		emu_snap_path = list_abs("snap", ref_dir);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	for(game_set::const_iterator i=gar.begin();i!=gar.end();++i) {
		if (i->emulator_get() == this) {
			if (conf_string_section_get(context, const_cast<char*>(i->name_get().c_str()), "softwarepath", &s)==0) {
				i->software_path_set(s);
			} else {
				i->software_path_set(emu_software_path);
			}
		}
	}
	conf_done(context);
	return true;
}

void dmess::scan_software_by_sys(game_container& gac, const string& software, const string& parent)
{
	string software_dir = software + parent;
	DIR* dir = opendir(cpath_export(software_dir));
	if (!dir)
		return;
	struct dirent* ddir;
	while ((ddir = readdir(dir))!=0) {
		string file = file_import(ddir->d_name);
		if (file_ext(file) == ".zip"  || file_ext(file) == ".7z") {
			string base_name = file_basename(file);
			game g;
			g.emulator_set(this);
			g.name_set(user_name_get() + "/" + parent + "/" + base_name);
			g.software_set(true);
			g.cloneof_set(user_name_get() + "/" + parent);
			g.romof_set(user_name_get() + "/" + parent);
			string path = software_dir + "/" + file;
			g.rom_zip_set_insert(path);
			g.auto_description_set(case_auto(file_basename(ddir->d_name)));
			gac.insert(gac.end(), g);
		}
	}
	closedir(dir);
}

void dmess::scan_software(game_container& gac, const game_set& gar)
{
	for(game_set::const_iterator i=gar.begin();i!=gar.end();++i) {
		if (i->emulator_get() == this) {
			int ptr = 0;
			while (ptr < i->software_path_get().length()) {
				string path = slash_add(token_get(i->software_path_get(), ptr, file_dir_separator()));
				token_skip(i->software_path_get(), ptr, file_dir_separator());
				scan_software_by_sys(gac, path, i->name_without_emulator_get());
			}
		}
	}
}

void dmess::scan_alias(game_set& gar, game_container& gac, const string& cfg)
{
	ifstream f(cpath_export(cfg));
	if (!f) {
		target_err("Error opening the '%s' configuration file '%s' for reading the alias.\n", user_name_get().c_str(), cpath_export(cfg));
		return;
	}
	game_set::const_iterator parent_g = gar.end();
	while (!f.eof()) {
		string s;
		getline(f, s, '\n');
		if (s.length() && s[0]!='#') {
			int ptr = 0;
			token_skip(s, ptr, " ");
			string first = token_get(s, ptr, " =");
			if (first.length()>=2 && first[0]=='[' && first[first.length()-1]==']') {
				string full_name = user_name_get() + "/" + string(first, 1, first.length()-2);
				parent_g = gar.find(game(full_name));
			} else {
				if (parent_g != gar.end()) {
					game g;
					g.emulator_set(this);
					g.name_set(parent_g->name_get() + string("/") + first);
					g.software_set(true);
					g.flag_set(true, flag_derived_alias);
					g.cloneof_set(parent_g->name_get());
					g.romof_set(parent_g->name_get());
					token_skip(s, ptr, " =");
					token_get(s, ptr, "#");
					if (ptr < s.length() && s[ptr]=='#') {
						++ptr;
						g.auto_description_set(strip_space(token_get(s, ptr, "|")));
						if (ptr < s.length() && s[ptr]=='|') ++ptr;
						g.year_set(strip_space(token_get(s, ptr, "|")));
						if (ptr < s.length() && s[ptr]=='|') ++ptr;
						g.manufacturer_set(strip_space(token_get(s, ptr, "|")));
					} else {
						g.auto_description_set(case_auto(first));
					}
					gac.insert(gac.end(), g);
				}
			}
		}
	}
	f.close();
}

bool dmess::load_software(game_set& gar, bool quiet)
{
	game_container gac;
	string config_file = slash_add(file_dir(config_exe_path_get())) + "mess.cfg";
	if (!validate_config_file(config_file))
		return false;
	scan_alias(gar, gac, config_file);
	scan_software(gac, gar);
	for(game_container::const_iterator i=gac.begin();i!=gac.end();++i)
		gar.insert(*i);
	return true;
}

string dmess::image_name_get(const string& snap_create, const string& name)
{
	char path_buffer[FILE_MAXPATH];
	snprintf(path_buffer, sizeof(path_buffer), "%s%.8s.png", slash_add(snap_create).c_str(), name.c_str());
	int snapno = 0;
	while (access(cpath_export(path_buffer), F_OK)==0) {
		snprintf(path_buffer, sizeof(path_buffer), "%s%.4s%04d.png", slash_add(snap_create).c_str(), name.c_str(), snapno);
		++snapno;
	}
	return path_buffer;
}

bool dmess::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	string snapshot_rename_dir;
	string image_create_file;
	string image_rename_file;
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	if (g.software_get()) {
		const game* bios_game = &g.bios_get();
		int i = 0;
		string dir = token_get(emu_snap_path, i, ":");
		string stripped_name = file_file(g.name_get());
		image_create_file = image_name_get(dir, bios_game->name_without_emulator_get());
		snapshot_rename_dir = slash_add(dir) + bios_game->name_without_emulator_get();
		image_rename_file = snapshot_rename_dir + "/" + stripped_name + ".png";
		argv[argc++] = strdup(cpath_export(config_exe_path));
		argv[argc++] = strdup(bios_game->name_without_emulator_get().c_str());
		if (g.flag_get(flag_derived_alias)) {
			argv[argc++] = strdup("-alias");
			argv[argc++] = strdup(stripped_name.c_str());
		} else {
			string rom = stripped_name;
			for(path_container::const_iterator ri=g.rom_zip_set_get().begin();ri!=g.rom_zip_set_get().end();++ri) {
				string zfile;
				unsigned zcrc;
				if (file_findinzip_byname(*ri, stripped_name, zfile, zcrc)) {
					rom = zfile;
					break;
				}
			}
			argv[argc++] = strdup("-cart");
			argv[argc++] = strdup(rom.c_str());
		}
	} else {
		argv[argc++] = strdup(cpath_export(config_exe_path));
		argv[argc++] = strdup(g.name_without_emulator_get().c_str());
	}
	argc = compile(g, argv, argc, user_cmd_arg, orientation);
	argv[argc] = 0;
	time_t duration;
	bool ret = run_process(duration, exe_dir_get(), argc, argv, ignore_error);
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (ret)
		g.time_set(g.time_get() + duration);
	if (g.software_get()) {
		if (access(cpath_export(image_create_file), F_OK)==0) {
			if (target_mkdir(cpath_export(snapshot_rename_dir)) != 0) {
				log_std(("WARNING:%s: error creating dir %s\n", user_name_get().c_str(), cpath_export(snapshot_rename_dir)));
			}
			if (rename(cpath_export(image_create_file), cpath_export(image_rename_file)) != 0) {
				log_std(("WARNING:%s: error moving file %s to %s\n", user_name_get().c_str(), cpath_export(image_create_file), cpath_export(image_rename_file)));
			}
		}
	}
	return true;
}

advmess::advmess(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: mame_mess(Aname, Aexe_path, Acmd_arg)
{
}

string advmess::type_get() const
{
	return "advmess";
}

bool advmess::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir_os = path_export(exe_dir_get());
	string config_file = path_abs(path_import(file_config_file_home("advmess.rc")), exe_dir_get());
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "dir_rom");
	conf_string_register(context, "dir_image");
	conf_string_register(context, "dir_snap");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "dir_rom", &s)==0) {
		emu_rom_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_rom_path = list_importmultidir("rom", ref_dir_os);
	}
	if (conf_string_section_get(context, "", "dir_image", &s)==0) {
		emu_software_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_software_path = list_importmultidir("image", ref_dir_os);
	}
	if (conf_string_section_get(context, "", "dir_snap", &s)==0) {
		emu_snap_path = list_importmultidir(s, ref_dir_os);
	} else {
		emu_snap_path = list_importmultidir("snap", ref_dir_os);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	config_rom_path = dir_cat(emu_rom_path, list_importmultidir(user_rom_path, ref_dir_os));
	config_alts_path = dir_cat(emu_snap_path, list_importmultidir(user_alts_path, ref_dir_os));
	config_icon_path = list_importmultidir(user_icon_path, ref_dir_os);
	config_flyer_path = list_importmultidir(user_flyer_path, ref_dir_os);
	config_cabinet_path = list_importmultidir(user_cabinet_path, ref_dir_os);
	config_marquee_path = list_importmultidir(user_marquee_path, ref_dir_os);
	config_title_path = list_importmultidir(user_title_path, ref_dir_os);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	for(game_set::const_iterator i=gar.begin();i!=gar.end();++i) {
		if (i->emulator_get() == this) {
			if (conf_string_section_get(context, const_cast<char*>(i->name_get().c_str()), "dir_image", &s)==0) {
				i->software_path_set(s);
			} else {
				i->software_path_set(emu_software_path);
			}
		}
	}
	conf_done(context);
	return true;
}

void advmess::scan_software_by_sys(game_container& gac, const string& software, const game& bios)
{
	string parent = bios.name_without_emulator_get();
	string software_dir = software + parent;
	DIR* dir = opendir(cpath_export(software_dir));
	if (!dir)
		return;
	struct dirent* ddir;
	while ((ddir = readdir(dir))!=0) {
		if (ddir->d_name[0] != '.') {
			bool found = false;
			string file = file_import(ddir->d_name);
			string ext = file_ext(file);
			if (ext == ".zip" || ext == ".7z") {
				found = true;
			} else if (ext.length() > 1) {
				string ext_without_dot = string(ext, 1, ext.length() - 1);
				for(machinedevice_container::const_iterator i=bios.machinedevice_bag_get().begin();!found && i!=bios.machinedevice_bag_get().end();++i) {
					for(machinedevice_ext_container::const_iterator j=i->ext_bag.begin();!found && j!=i->ext_bag.end();++j) {
						if (ext_without_dot == *j)
							found = true;
					}
				}
			}
			if (found) {
				string base_name = file_basename(file);
				game g;
				g.emulator_set(this);
				g.name_set(user_name_get() + "/" + parent + "/" + base_name);
				g.software_set(true);
				g.cloneof_set(user_name_get() + "/" + parent);
				g.romof_set(user_name_get() + "/" + parent);
				string path = software_dir + "/" + file;
				g.rom_zip_set_insert(path);
				g.auto_description_set(case_auto(file_basename(ddir->d_name)));
				gac.insert(gac.end(), g);
			}
		}
	}
	closedir(dir);
}

void advmess::scan_software(game_container& gac, const game_set& gar)
{
	for(game_set::const_iterator i=gar.begin();i!=gar.end();++i) {
		if (i->emulator_get() == this) {
			int ptr = 0;
			while (ptr < i->software_path_get().length()) {
				string path = slash_add(token_get(i->software_path_get(), ptr, file_dir_separator()));
				token_skip(i->software_path_get(), ptr, file_dir_separator());
				scan_software_by_sys(gac, path, *i);
			}
		}
	}
}

bool advmess::load_software(game_set& gar, bool quiet)
{
	game_container gac;
	scan_software(gac, gar);
	for(game_container::const_iterator i=gac.begin();i!=gac.end();++i)
		gar.insert(*i);
	return true;
}

string advmess::image_name_get(const string& snap_create, const string& name)
{
	char path_buffer[FILE_MAXPATH];
	snprintf(path_buffer, sizeof(path_buffer), "%s%.8s.png", slash_add(snap_create).c_str(), name.c_str());
	int snapno = 0;
	while (access(cpath_export(path_buffer), F_OK)==0) {
		snprintf(path_buffer, sizeof(path_buffer), "%s%.4s%04d.png", slash_add(snap_create).c_str(), name.c_str(), snapno);
		++snapno;
	}
	return path_buffer;
}

string advmess::clip_name_get(const string& clip_create, const string& name)
{
	char path_buffer[FILE_MAXPATH];
	snprintf(path_buffer, sizeof(path_buffer), "%s%.8s.mp4", slash_add(clip_create).c_str(), name.c_str());
	int snapno = 0;
	while (access(cpath_export(path_buffer), F_OK)==0) {
		snprintf(path_buffer, sizeof(path_buffer), "%s%.4s%04d.mp4", slash_add(clip_create).c_str(), name.c_str(), snapno);
		++snapno;
	}
	return path_buffer;
}

string advmess::sound_name_get(const string& sound_create, const string& name)
{
	char path_buffer[FILE_MAXPATH];
	snprintf(path_buffer, sizeof(path_buffer), "%s%.8s.wav", slash_add(sound_create).c_str(), name.c_str());
	int snapno = 0;
	while (access(cpath_export(path_buffer), F_OK)==0) {
		snprintf(path_buffer, sizeof(path_buffer), "%s%.4s%04d.wav", slash_add(sound_create).c_str(), name.c_str(), snapno);
		++snapno;
	}
	return path_buffer;
}

bool advmess::compile_ext(const game& g, unsigned& argc, const char* argv[], const string& ext) const
{
	for(machinedevice_container::const_iterator i=g.machinedevice_bag_get().begin();i!=g.machinedevice_bag_get().end();++i) {
		for(machinedevice_ext_container::const_iterator j=i->ext_bag.begin();j!=i->ext_bag.end();++j) {
			log_std(("menu:advmess: compile check ext .%s\n", j->c_str()));
			if (case_equal(ext, string(".") + *j)) {
				string option = "-dev_" + i->name;
				argv[argc] = strdup(option.c_str());
				++argc;
				log_std(("menu:advmess: ext match for %s\n", i->name.c_str()));
				return true;
			}
		}
	}
	return false;
}

bool advmess::compile_zip(const game& g, unsigned& argc, const char* argv[], const string& zip_file) const
{
	adv_zip* zip;
	adv_zipent* ent;
	bool something_found = false;
	if (access(cpath_export(zip_file), F_OK)!=0)
		return false;
	log_std(("menu:advmess: compile zip %s\n", cpath_export(zip_file)));
	zip = zip_open(cpath_export(zip_file));
	if (!zip)
		return false;
	string zip_name = file_file(file_basename(zip_file));
	while ((ent = zip_read(zip))!=0) {
		log_std(("menu:advmess: compile in zip %s\n", ent->name));
		string zpath = ent->name;
		string zfile = file_file(zpath);
		string zname = file_basename(zfile);
		string zext = file_ext(zfile);
                if (compile_ext(g, argc, argv, zext)) {
			string spec = zip_name + '=' + zfile;
			argv[argc] = strdup(spec.c_str());
			++argc;
			something_found = true;
		}
	}
	zip_close(zip);
	return something_found;
}

bool advmess::compile_single(const game& g, unsigned& argc, const char* argv[], const string& file) const
{
	string ext = file_ext(file);
	log_std(("menu:advmess: compile file %s\n", cpath_export(file)));
	if (compile_ext(g, argc,  argv, ext)) {
		argv[argc] = strdup(file_file(file).c_str());
		++argc;
		return true;
	}
	return false;
}

bool advmess::compile_file(const game& g, unsigned& argc, const char* argv[], const string& file) const
{
	if (file_ext(file) == ".zip")
		return compile_zip(g, argc, argv, file);
	else
		return compile_single(g, argc, argv, file);
}

bool advmess::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	string snapshot_rename_dir;
	string image_create_file;
	string image_rename_file;
	string clip_create_file;
	string clip_rename_file;
	string sound_create_file;
	string sound_rename_file;
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	if (!bios)
		bios = &g.bios_get();
	if (g.software_get()) {
		bool found = false;
		int i = 0;
		string dir = token_get(emu_snap_path, i, ":");
		string stripped_name = file_file(g.name_get());
		image_create_file = image_name_get(dir, bios->name_without_emulator_get());
		clip_create_file = clip_name_get(dir, bios->name_without_emulator_get());
		sound_create_file = sound_name_get(dir, bios->name_without_emulator_get());
		snapshot_rename_dir = slash_add(dir) + bios->name_without_emulator_get();
		image_rename_file = snapshot_rename_dir + "/" + stripped_name + ".png";
		clip_rename_file = snapshot_rename_dir + "/" + stripped_name + ".mp4";
		sound_rename_file = snapshot_rename_dir + "/" + stripped_name + ".wav";
		log_std(("%s: image path %s\n", user_name_get().c_str(), cpath_export(image_create_file)));
		log_std(("%s: clip path %s\n", user_name_get().c_str(), cpath_export(clip_create_file)));
		log_std(("%s: sound path %s\n", user_name_get().c_str(), cpath_export(sound_create_file)));
		argv[argc++] = strdup(cpath_export(config_exe_path));
		argv[argc++] = strdup(bios->name_without_emulator_get().c_str());
		string rom = stripped_name;
		for(path_container::const_iterator ri=g.rom_zip_set_get().begin();ri!=g.rom_zip_set_get().end();++ri) {
			if (compile_file(g.bios_get(), argc, argv, *ri)) {
				found = true;
				break;
			}
		}
		if (!found) {
			log_std(("menu:advmess: compile abort\n"));
			for(int k=0;k<argc;++k)
				free(const_cast<char*>(argv[k]));
			return false;
		}
	} else {
		argv[argc++] = strdup(cpath_export(config_exe_path));
		argv[argc++] = strdup(g.name_without_emulator_get().c_str());
	}
	if (attenuation < -32)
		attenuation = -32;
	if (attenuation > 0)
		attenuation = 0;
	argv[argc++] = strdup("-sound_volume");
	ostringstream att;
	att << attenuation;
	argv[argc++] = strdup(att.str().c_str());
	argc = compile(g, argv, argc, user_cmd_arg, orientation);
	argv[argc] = 0;
	time_t duration;
	bool ret = run_process(duration, exe_dir_get(), argc, argv, ignore_error);
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (ret)
		g.time_set(g.time_get() + duration);
	if (g.software_get()) {
		if (access(cpath_export(image_create_file), F_OK)==0) {
			if (target_mkdir(cpath_export(snapshot_rename_dir)) != 0) {
				log_std(("WARNING:%s: error creating dir %s\n", user_name_get().c_str(), cpath_export(snapshot_rename_dir)));
			}
			if (rename(cpath_export(image_create_file), cpath_export(image_rename_file)) != 0) {
				log_std(("WARNING:%s: error moving file %s to %s\n", user_name_get().c_str(), cpath_export(image_create_file), cpath_export(image_rename_file)));
			}
		}
		if (access(cpath_export(clip_create_file), F_OK)==0) {
			if (target_mkdir(cpath_export(snapshot_rename_dir)) != 0) {
				log_std(("WARNING:%s: error creating dir %s\n", user_name_get().c_str(), cpath_export(snapshot_rename_dir)));
			}
			if (rename(cpath_export(clip_create_file), cpath_export(clip_rename_file)) != 0) {
				log_std(("WARNING:%s: error moving file %s to %s\n", user_name_get().c_str(), cpath_export(clip_create_file), cpath_export(clip_rename_file)));
			}
		}
		if (access(cpath_export(sound_create_file), F_OK)==0) {
			if (target_mkdir(cpath_export(snapshot_rename_dir)) != 0) {
				log_std(("WARNING:%s: error creating dir %s\n", user_name_get().c_str(), cpath_export(snapshot_rename_dir)));
			}
			if (rename(cpath_export(sound_create_file), cpath_export(sound_rename_file)) != 0) {
				log_std(("WARNING:%s: error moving file %s to %s\n", user_name_get().c_str(), cpath_export(sound_create_file), cpath_export(sound_rename_file)));
			}
		}
	}
	return true;
}

mess_mess::mess_mess(const string& Aname, const string& Asystem, const string& Aexe_path, const string& Acmd_arg)
: mame_info(Aname, Aexe_path, Acmd_arg)
{
	emu_system = Asystem;
}

mess_mess::~mess_mess() {
}

string mess_mess::type_get() const
{
	return "mess_mess";
}

bool mess_mess::is_empty() const
{
	return false;
}

void mess_mess::attrib_load()
{
	emulator::attrib_load();
	exclude_clone_effective = exclude_clone_orig;
}

void mess_mess::attrib_save()
{
	emulator::attrib_save();
	exclude_clone_orig = exclude_clone_effective;
}

bool mess_mess::attrib_set(const string& value0, const string& value1)
{
	if (emulator::attrib_set(value0, value1))
		return true;
	if (value0 == "clone") {
		if (!tristate(exclude_clone_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void mess_mess::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	emulator::attrib_get(config_context, section, tag);
	conf_string_set(config_context, section, tag, attrib_compile("clone", tristate(exclude_clone_orig)).c_str());
}

bool mess_mess::filter(const game& g) const
{
	if (g.software_get()) {
		if (exclude_missing_effective == exclude && !g.present_tree_get())
			return false;
		if (exclude_missing_effective == exclude_not && g.present_tree_get())
			return false;
		if (exclude_clone_effective == exclude && g.parent_get()->software_get())
			return false;
		if (exclude_clone_effective == exclude_not && !g.parent_get()->software_get())
			return false;
	} else {
		return false;
	}
	if (g.flag_get(flag_derived_resource))
		return false;
	return true;
}

int mess_mess::attrib_run(int x, int y)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("Present or Missing", " Only\tPresent", " Only\tMissing", exclude_missing_effective, 0));
	ch.insert(ch.end(), choice("Parent or Clone", " Only\tParent", " Only\tClone", exclude_clone_effective, 0));
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" " + user_name_get() + " Filters", x, y, ATTRIB_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		exclude_missing_effective = ch[0].tristate_get();
		exclude_clone_effective = ch[1].tristate_get();
	}
	return key;
}

bool mess_mess::update_xml(const string& xml_dir)
{
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".xml").c_str())), dir_cwd());
	target_out("Updating the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	argv[argc++] = strdup(cpath_export(config_exe_path_get()));
	argv[argc++] = strdup(emu_system.c_str());
	argv[argc++] = strdup("-listxml");
	argv[argc] = 0;
	int r = target_spawn_redirect(argv[0], argv, cpath_export(xml_file));
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (!spawn_check(r, false)) {
		remove(cpath_export(xml_file));
		return false;
	}
	return true;
}

bool mess_mess::load_game(const string& xml_dir, game_set& gar, bool quiet)
{
	if (!mame_info::load_game(xml_dir, gar, quiet))
		return false;
	game_set::const_iterator i = gar.find(user_name_get() + "/" + emu_system);
	if (i!=gar.end()) {
		if (!i->cloneof_get().empty()) {
			string cloneof = i->cloneof_get();
			game g;
			g.name_set(cloneof);
			g.auto_description_set(case_auto(cloneof));
			g.emulator_set(this);
			g.size_set(0);
			gar.insert(g);
		} else {
			i->size_set(0);
		}
	} else {
		return false;
	}
	return true;
}

void mess_mess::scan_software_dir(const game_set& gar, const string& dir, bool quiet)
{
	DIR* d = opendir(cpath_export(dir));
	if (!d) return;
	struct dirent* dd;
	while ((dd = readdir(d))!=0) {
		string file = file_import(dd->d_name);
		if (file_ext(file) == ".zip" || file_ext(file) == ".7z") {
			scan_game(gar, dir + "/" + file, user_name_get() + "/" + file_file(dir) + "/" + file_basename(file));
		} else if (file != "" && file != "." && file != ".." && file_ext(file) == "") {
			scan_game(gar, dir + "/" + file, user_name_get() + "/" + file_file(dir) + "/" + file);
		}
	}
	closedir(d);
}

void mess_mess::scan_software(const game_set& gar, const string& hash, bool quiet)
{
	string dirlist = config_rom_path_get();
	unsigned i = 0;
	while (i<dirlist.length()) {
		int end = dirlist.find(':', i);
		if (end == string::npos) {
			scan_software_dir(gar, string(dirlist, i) + "/" + hash, quiet);
			i = dirlist.size();
		} else {
			scan_software_dir(gar, string(dirlist, i, end-i) + "/" + hash, quiet);
			i = end + 1;
		}
	}
}

bool mess_mess::load_software_xml(game_set& gar, const string& xml_file)
{
	ifstream f(cpath_export(xml_file), ios::in | ios::binary);
	if (!f) {
		return false;
	}
	if (!load_xml(f, gar)) {
		f.close();
		return false;
	}
	f.close();
	return true;
}

bool mess_mess::load_software(game_set& gar, bool quiet)
{
	game_set::const_iterator system = gar.find(user_name_get() + "/" + emu_system);
	if (system!=gar.end()) {
		for(softwarelist_container::const_iterator s=system->softwarelist_bag_get().begin();s!=system->softwarelist_bag_get().end();++s) {
			unsigned i = 0;
			string dir_hash = "";
			int end = emu_hash_path.find(':', i);
			if (end == string::npos) {
				dir_hash = string(emu_hash_path, i);
				i = emu_hash_path.size();
			} else {
				dir_hash = string(emu_hash_path, i, end-i);
				i = end + 1;
			}
			string xml_file = file_config_file_home((slash_add(dir_hash) + s->name + ".xml").c_str());
			if (!load_software_xml(gar, xml_file)) {
				target_err("Error opening or reading the '%s' hash file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
			}
			scan_software(gar, s->name, quiet);
			if (s->status == "original" && !s->filter.empty()) {
				for(game_set::const_iterator gi=gar.begin();gi!=gar.end();++gi) {
					if (gi->emulator_get() == this && gi->software_get()) {
						for(softwarelist_container::const_iterator j=gi->softwarelist_bag_get().begin();j!=gi->softwarelist_bag_get().end();++j) {
							if (j->name == s->name && j->status == "compatibility") {
								size_t pos = j->filter.find(s->filter);
								if (pos == string::npos)
									gi->flag_set(true, flag_derived_resource);
							}
						}
					}
				}
			}
		}
		for(game_set::const_iterator i=gar.begin();i!=gar.end();++i) {
			if (i->emulator_get() == this) {
				if (i->software_get()) {
					if (i->cloneof_get().length() != 0) {
						string game_name = i->name_get();
						string parent = i->cloneof_get();
						if (i->flag_get(flag_derived_resource)) {
							(const_cast<game*>((&*i)))->cloneof_set(system->name_get());
						} else {
							game_set::iterator j = gar.find(game(parent));
							if (j == gar.end()) {
								(const_cast<game*>((&*i)))->cloneof_set(system->name_get());
							} else if (j->flag_get(flag_derived_resource)) {
								(const_cast<game*>((&*i)))->cloneof_set(system->name_get());
								for(game_set::const_iterator k=gar.begin();k!=gar.end();++k) {
									if (k->emulator_get() == this) {
										if (k->cloneof_get() == parent) {
											(const_cast<game*>((&*k)))->cloneof_set(game_name);
										}
									}
								}
							}
						}
					} else {
						(const_cast<game*>((&*i)))->cloneof_set(system->name_get());
					}
				}
			}
		}
		return true;
	}
	return false;
}

string mess_mess::load_path(const game_set& gar, const string& path) const
{
	string dirlist = path;
	game_set::const_iterator system = gar.find(user_name_get() + "/" + emu_system);
	if (system!=gar.end()) {
		for(softwarelist_container::const_iterator s=system->softwarelist_bag_get().begin();s!=system->softwarelist_bag_get().end();++s) {
			unsigned j = 0;
			while (j<path.length()) {
				string dir = "";
				int end = path.find(':', j);
				if (end == string::npos) {
					dir = string(path, j);
					j = path.size();
				} else {
					dir = string(path, j, end-j);
					j = end + 1;
				}
				if (dir.size()) {
					if (dirlist.size())
						dirlist += ":" + slash_add(dir) + s->name;
					else
						dirlist = slash_add(dir) + s->name;
				}
			}
		}
	}
	return dirlist;
}

unsigned mess_mess::preview_set(game_set& gar) const
{
	unsigned preview = 0;
	string alts_path = load_path(gar, config_alts_path_get());
	gar.preview_mess_list_set(alts_path, user_name_get(), &game::preview_snap_set_ifmissing, ".png", ".pcx");
	gar.preview_mess_list_set(alts_path, user_name_get(), &game::preview_clip_set_ifmissing, ".mp4", "");
	gar.preview_mess_list_set(alts_path, user_name_get(), &game::preview_sound_set_ifmissing, ".mp3", ".wav");
	if (gar.preview_mess_list_set(config_icon_path_get(), user_name_get(), &game::preview_icon_set_ifmissing, ".ico", ""))
		preview |= preview_icon;
	if (gar.preview_mess_list_set(config_flyer_path_get(), user_name_get(), &game::preview_flyer_set_ifmissing, ".png", ".pcx"))
		preview |= preview_flyer;
	if (gar.preview_mess_list_set(config_cabinet_path_get(), user_name_get(), &game::preview_cabinet_set_ifmissing, ".png", ".pcx"))
		preview |= preview_cabinet;
	if (gar.preview_mess_list_set(config_marquee_path_get(), user_name_get(), &game::preview_marquee_set_ifmissing, ".png", ".pcx"))
		preview |= preview_marquee;
	if (gar.preview_mess_list_set(config_title_path_get(), user_name_get(), &game::preview_title_set_ifmissing, ".png", ".pcx"))
		preview |= preview_title;
	return preview;
}

void mess_mess::update(const game& g) const
{
}

bool mess_mess::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	if (!bios)
		bios = &g.bios_get();
	argv[argc++] = strdup(cpath_export(config_exe_path));
	argv[argc++] = strdup(emu_system.c_str());
	machinedevice_container::const_iterator i=g.machinedevice_bag_get().begin();
	if (i!=g.machinedevice_bag_get().end()) {
		string softwareinterface = (*i).name;
		for (machinedevice_container::const_iterator j=bios->machinedevice_bag_get().begin();j!=bios->machinedevice_bag_get().end();++j) {
			if (j->name == softwareinterface) {
				string brief_tag = "-" + (*j).brief;
				argv[argc++] = strdup(brief_tag.c_str());
				break;
			}
		}
	}
	path_container::const_iterator j=g.rom_zip_set_get().begin();
	if (j!=g.rom_zip_set_get().end()) {
		string file = file_file(*j);
		string file_name = file_basename(file);
		argv[argc++] = strdup(file_name.c_str());
	}
	argc = compile(g, argv, argc, user_cmd_arg, orientation);
	argv[argc] = 0;
	time_t duration;
	bool ret = run_process(duration, exe_dir_get(), argc, argv, ignore_error);
	for(int k=0;k<argc;++k)
		free(const_cast<char*>(argv[k]));
	if (ret) {
		g.time_set(g.time_get() + duration);
		g.session_set(g.session_get() + 1);
	}
	return true;
}

sdlmess::sdlmess(const string& Aname, const string& Aini, const string& Asystem, const string& Aexe_path, const string& Acmd_arg)
	: mess_mess(Aname, Asystem, Aexe_path, Acmd_arg)
{
	cfg_ini = (Aini == "sdlmame") ? "mame.ini" : "mess.ini";
}

bool sdlmess::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string home_dir;

#ifdef __WIN32__
	string ref_dir = exe_dir_get();
	home_dir = ref_dir;
	string config_file = slash_add(ref_dir) + cfg_ini;
#else
	char* home = getenv("HOME");
	if (!home || !*home) {
		target_err("Environment variable HOME not set.\n");
		return false;
	}
	home_dir = home;
	string ref_dir = slash_add(home) + "." + file_basename(cfg_ini);
	string config_file = path_import(slash_add(ref_dir) + cfg_ini);
#endif

	if (!validate_config_file(config_file)) {
		return false;
	}
	context = conf_init();
	conf_string_register(context, "rompath");
	conf_string_register(context, "hashpath");
	conf_string_register(context, "snapshot_directory");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "rompath", &s)==0) {
		string replace = subs(quotes_remove(s), "$HOME", home_dir);
		emu_rom_path = list_abs(list_import_from_dos_forced(list_import(replace)), ref_dir);
	} else {
		emu_rom_path = list_abs(list_import_from_dos_forced(list_import("roms")), ref_dir);
	}
	if (conf_string_section_get(context, "", "hashpath", &s)==0) {
		string replace = subs(quotes_remove(s), "$HOME", home_dir);
		emu_hash_path = list_abs(list_import_from_dos_forced(list_import(replace)), ref_dir);
	} else {
		emu_hash_path = list_abs(list_import_from_dos_forced(list_import("hash")), ref_dir);
	}
	if (conf_string_section_get(context, "", "snapshot_directory", &s)==0) {
		string replace = subs(quotes_remove(s), "$HOME", home_dir);
		emu_snap_path = list_abs(list_import_from_dos_forced(list_import(replace)), ref_dir);
	} else {
		emu_snap_path = list_abs(list_import_from_dos_forced(list_import("snap")), ref_dir);
	}
	emu_software_path = "";
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_hash_path %s\n", user_name_get().c_str(), cpath_export(emu_hash_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	return true;
}

wmess::wmess(const string& Aname, const string& Aini, const string& Asystem, const string& Aexe_path, const string& Acmd_arg)
	: mess_mess(Aname, Asystem, Aexe_path, Acmd_arg)
{
	cfg_ini = Aini + ".ini";
}

bool wmess::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir = exe_dir_get();
	string config_file = slash_add(ref_dir) + cfg_ini;
	if (!validate_config_file(config_file)) {
			return false;
	}
	context = conf_init();
	conf_string_register(context, "rompath");
	conf_string_register(context, "snapshot_directory");
	conf_string_register(context, "hashpath");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 1, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	if (conf_string_section_get(context, "", "rompath", &s)==0) {
		emu_rom_path = list_abs(list_import(quotes_remove(s)), ref_dir);
	} else {
		emu_rom_path = list_abs(list_import("roms"), ref_dir);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "", "snapshot_directory", &s)==0) {
		emu_snap_path = list_abs(list_import(quotes_remove(s)), ref_dir);
	} else {
		emu_snap_path = list_abs(list_import("snap"), ref_dir);
	}
	if (conf_string_section_get(context, "", "hashpath", &s)==0) {
		emu_hash_path = list_abs(list_import(quotes_remove(s)), ref_dir);
	} else {
		emu_hash_path = list_abs(list_import("hash"), ref_dir);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	return true;
}

raine_info::raine_info(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: emulator(Aname, Aexe_path, Acmd_arg)
{
	exclude_clone_orig = exclude;
	exclude_bad_orig = exclude;
	exclude_vertical_orig = include;
}

raine_info::~raine_info() {
}

int raine_info::attrib_run(int x, int y)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("Present or Missing", " Only\tPresent", " Only\tMissing", exclude_missing_effective, 0));
	ch.insert(ch.end(), choice("Working or Preliminary", " Only\tWorking", " Only\tPreliminary", exclude_bad_effective, 0));
	ch.insert(ch.end(), choice("Parent or Clone", " Only\tParent", " Only\tClone", exclude_clone_effective, 0));
	ch.insert(ch.end(), choice("Any Orientation", " Only\tHorizontal", " Only\tVertical", exclude_vertical_effective, 0));
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" " + user_name_get() + " Filters", x, y, ATTRIB_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		exclude_missing_effective = ch[0].tristate_get();
		exclude_bad_effective = ch[1].tristate_get();
		exclude_clone_effective = ch[2].tristate_get();
		exclude_vertical_effective = ch[3].tristate_get();
	}
	return key;
}

void raine_info::attrib_load()
{
	emulator::attrib_load();
	exclude_clone_effective = exclude_clone_orig;
	exclude_bad_effective = exclude_bad_orig;
	exclude_vertical_effective = exclude_vertical_orig;
}

void raine_info::attrib_save()
{
	emulator::attrib_save();
	exclude_clone_orig = exclude_clone_effective;
	exclude_bad_orig = exclude_bad_effective;
	exclude_vertical_orig = exclude_vertical_effective;
}

bool raine_info::attrib_set(const string& value0, const string& value1)
{
	if (emulator::attrib_set(value0, value1))
		return true;
	if (value0 == "clone") {
		if (!tristate(exclude_clone_orig, value1))
			return false;
	} else if (value0 == "bad") {
		if (!tristate(exclude_bad_orig, value1))
			return false;
	} else if (value0 == "vertical") {
		if (!tristate(exclude_vertical_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void raine_info::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	emulator::attrib_get(config_context, section, tag);
	conf_string_set(config_context, section, tag, attrib_compile("clone", tristate(exclude_clone_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("bad", tristate(exclude_bad_orig)).c_str());
	conf_string_set(config_context, section, tag, attrib_compile("vertical", tristate(exclude_vertical_orig)).c_str());
}

bool raine_info::filter(const game& g) const
{
	if (!emulator::filter(g))
		return false;
	if (exclude_clone_effective == exclude && g.parent_get()!=0)
			return false;
	if (exclude_clone_effective == exclude_not && g.parent_get()==0)
		return false;
	bool good;
	if (exclude_clone_effective == exclude)
		good = g.play_best_get() != play_preliminary;
	else
		good = g.play_get() != play_preliminary;
	if (exclude_bad_effective == exclude && !good)
		return false;
	if (exclude_bad_effective == exclude_not && good)
		return false;
	if (exclude_vertical_effective == exclude && g.flag_get(flag_derived_vertical))
		return false;
	if (exclude_vertical_effective == exclude_not && !g.flag_get(flag_derived_vertical))
		return false;
	return true;
}

void raine_info::cache(const game_set& gar, const game& g) const
{
	emulator::cache(gar, g);
}

bool raine_info::tree_get() const
{
	return exclude_clone_effective == exclude;
}

bool raine_info::load_info(game_set& gar)
{
	info_t token = info_token_get();
	while (token!=info_eof) {
		if (token != info_symbol) return false;
		bool isgame = strcmp(info_text_get(), "game")==0;
		if (isgame) {
			if (info_token_get() != info_open) return false;
			game g;
			g.emulator_set(this);
			token = info_token_get();
			while (token != info_close) {
				if (token != info_symbol)
					return false;
				if (strcmp(info_text_get(), "name")==0) {
					info_t nt = info_token_get();
					if (nt != info_symbol && nt != info_string) return false;
					g.name_set(user_name_get() + "/" + info_text_get());
				} else if (strcmp(info_text_get(), "description")==0) {
					if (info_token_get() != info_string) return false;
					g.auto_description_set(normalize_menu_string(info_text_get()));
				} else if (strcmp(info_text_get(), "manufacturer")==0) {
					if (info_token_get() != info_string) return false;
					g.manufacturer_set(info_text_get());
				} else if (strcmp(info_text_get(), "year")==0) {
					info_t yt = info_token_get();
					if (yt != info_symbol && yt != info_string) return false;
					g.year_set(info_text_get());
				} else if (strcmp(info_text_get(), "cloneof")==0) {
					info_t ct = info_token_get();
					if (ct != info_symbol && ct != info_string) return false;
					g.cloneof_set(user_name_get() + "/" + info_text_get());
				} else if (strcmp(info_text_get(), "romof")==0) {
					if (info_token_get() != info_symbol) return false;
					g.romof_set(user_name_get() + "/" + info_text_get());
				} else if (strcmp(info_text_get(), "driver")==0) {
					if (info_token_get() != info_open)  return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "status")==0) {
							if (info_token_get() != info_symbol) return false;
							if (strcmp(info_text_get(), "preliminary")==0)
								g.play_set(play_preliminary);
						} else if (strcmp(info_text_get(), "color")==0) {
							if (info_token_get() != info_symbol) return false;
							if (strcmp(info_text_get(), "preliminary")==0)
								g.play_set(play_preliminary);
						} else if (strcmp(info_text_get(), "sound")==0) {
							if (info_token_get() != info_symbol) return false;
							if (strcmp(info_text_get(), "preliminary")==0)
								g.play_set(play_preliminary);
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
				} else if (strcmp(info_text_get(), "video")==0)  {
					if (info_token_get() != info_open)  return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "orientation")==0) {
							if (info_token_get() != info_symbol) return false;
							g.flag_set(strcmp(info_text_get(), "vertical") == 0, flag_derived_vertical);
						} else if (strcmp(info_text_get(), "x")==0) {
							if (info_token_get() != info_symbol) return false;
							g.sizex_set(atoi(info_text_get()));
						} else if (strcmp(info_text_get(), "y")==0) {
							if (info_token_get() != info_symbol) return false;
							g.sizey_set(atoi(info_text_get()));
						} else if (strcmp(info_text_get(), "aspectx")==0) {
							if (info_token_get() != info_symbol) return false;
							g.aspectx_set(atoi(info_text_get()));
						} else if (strcmp(info_text_get(), "aspecty")==0) {
							if (info_token_get() != info_symbol) return false;
							g.aspecty_set(atoi(info_text_get()));
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
				} else if (strcmp(info_text_get(), "rom")==0) {
					unsigned size = 0;
					bool merge = false;
					if (info_token_get() != info_open) return false;
					token = info_token_get();
					while (token != info_close) {
						if (token != info_symbol) return false;
						if (strcmp(info_text_get(), "size")==0) {
							if (info_token_get() != info_symbol) return false;
							size = atoi(info_text_get());
						} else if (strcmp(info_text_get(), "merge")==0) {
							if (info_token_get() != info_symbol) return false;
							merge = true;
						} else {
							if (info_skip_value() == info_error) return false;
						}
						token = info_token_get();
					}
					if (!merge)
						g.size_set(g.size_get() + size);
				} else {
					if (info_skip_value() == info_error) return false;
				}
				token = info_token_get();
			}
			gar.insert(g);
		} else {
			if (info_skip_value() == info_error)
				return false;
		}
		token = info_token_get();
	}
	return true;
}

bool raine_info::load_game(const string& xml_dir, game_set& gar, bool quiet)
{
	struct stat st_info;
	struct stat st_mame;
	int err_info;
	int err_exe;
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".lst").c_str())), dir_cwd());
	err_info = stat(cpath_export(info_file), &st_info);
	err_exe = stat(cpath_export(config_exe_path_get()), &st_mame);
	if (file_ext(config_exe_path_get()) != ".bat"
		&& err_exe==0
		&& (err_info!=0 || st_info.st_mtime < st_mame.st_mtime)
		&& (err_info!=0 || access(cpath_export(info_file), W_OK)==0)
	) {
		target_out("Updating the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(info_file));
		const char* argv[TARGET_MAXARG];
		unsigned argc = 0;
		argv[argc++] = strdup(cpath_export(config_exe_path_get()));
		argv[argc++] = strdup("-gamenfo");
		argv[argc] = 0;
		int r = target_spawn_redirect(argv[0], argv, cpath_export(info_file));
		for(int i=0;i<argc;++i)
			free(const_cast<char*>(argv[i]));
		bool result = spawn_check(r, false);
		if (!result)
			return false;
	}
	ifstream f(cpath_export(info_file), ios::in | ios::binary);
	if (!f) {
		target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(info_file));
		target_err("Try running manually the command: '%s -gameinfo > %s'.\n", user_exe_path.c_str(), cpath_export(info_file));
		return false;
	}
	info_init(info_ext_get, info_ext_unget, &f);
	if (!load_info(gar)) {
		info_done();
		f.close();
		target_err("Error reading the '%s' information from file '%s' at row %d column %d.\n", user_name_get().c_str(), cpath_export(info_file), info_row_get()+1, info_col_get()+1);
		return false;
	}
	info_done();
	f.close();
	return true;
}

bool raine_info::load_software(game_set&, bool quiet)
{
	return true;
}

draine::draine(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: raine_info(Aname, Aexe_path, Acmd_arg)
{
}

string draine::type_get() const
{
	return "draine";
}

bool draine::load_cfg(const game_set& gar, bool quiet)
{
	const char* s;
	adv_conf* context;
	string ref_dir = exe_dir_get();
	string config_file = slash_add(ref_dir) + "config/raine.cfg";
	if (!validate_config_file(config_file))
		return false;
	context = conf_init();
	conf_string_register(context, "rom_dir_0");
	conf_string_register(context, "rom_dir_1");
	conf_string_register(context, "rom_dir_2");
	conf_string_register(context, "rom_dir_3");
	conf_string_register(context, "screenshots");
	if (conf_input_file_load_adv(context, 0, cpath_export(config_file), 0, 1, 0, 0, 0, 0, 0) != 0) {
		target_err("Error loading the configuration file %s.\n", cpath_export(config_file));
		conf_done(context);
		return false;
	}
	emu_rom_path = "";
	if (conf_string_section_get(context, "Directories", "rom_dir_0", &s)==0) {
		emu_rom_path = dir_cat(emu_rom_path, list_abs(list_import(s), ref_dir));
	}
	if (conf_string_section_get(context, "Directories", "rom_dir_1", &s)==0) {
		emu_rom_path = dir_cat(emu_rom_path, list_abs(list_import(s), ref_dir));
	}
	if (conf_string_section_get(context, "Directories", "rom_dir_2", &s)==0) {
		emu_rom_path = dir_cat(emu_rom_path, list_abs(list_import(s), ref_dir));
	}
	if (conf_string_section_get(context, "Directories", "rom_dir_3", &s)==0) {
		emu_rom_path = dir_cat(emu_rom_path, list_abs(list_import(s), ref_dir));
	}
	if (emu_rom_path.length() == 0) {
		emu_rom_path = list_abs(list_import("roms"), ref_dir);
	}
	emu_software_path = "";
	if (conf_string_section_get(context, "Directories", "screenshots", &s)==0) {
		emu_snap_path = list_abs(list_import(s), ref_dir);
	} else {
		emu_snap_path = list_abs(list_import("screens"), ref_dir);
	}
	log_std(("%s: emu_rom_path %s\n", user_name_get().c_str(), cpath_export(emu_rom_path)));
	log_std(("%s: emu_software_path %s\n", user_name_get().c_str(), cpath_export(emu_software_path)));
	log_std(("%s: emu_snap_path %s\n", user_name_get().c_str(), cpath_export(emu_snap_path)));
	conf_done(context);
	config_rom_path = dir_cat(emu_rom_path, list_abs(list_import(user_rom_path), ref_dir));
	config_alts_path = dir_cat(emu_snap_path, list_abs(list_import(user_alts_path), ref_dir));
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	log_std(("%s: rom_path %s\n", user_name_get().c_str(), cpath_export(config_rom_path)));
	log_std(("%s: alts_path %s\n", user_name_get().c_str(), cpath_export(config_alts_path)));
	log_std(("%s: icon_path %s\n", user_name_get().c_str(), cpath_export(config_icon_path)));
	log_std(("%s: flyer_path %s\n", user_name_get().c_str(), cpath_export(config_flyer_path)));
	log_std(("%s: cabinet_path %s\n", user_name_get().c_str(), cpath_export(config_cabinet_path)));
	log_std(("%s: marquee_path %s\n", user_name_get().c_str(), cpath_export(config_marquee_path)));
	log_std(("%s: title_path %s\n", user_name_get().c_str(), cpath_export(config_title_path)));
	scan_dirlist(gar, config_rom_path_get(), quiet);
	return true;
}

bool draine::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	const char* argv[TARGET_MAXARG];
	unsigned argc = 0;
	argv[argc++] = strdup(cpath_export(config_exe_path_get()));
	argv[argc++] = strdup("-game");
	argv[argc++] = strdup(g.name_without_emulator_get().c_str());
	argv[argc++] = strdup("-nogui");
	argc = compile(g, argv, argc, user_cmd_arg, orientation);
	argv[argc] = 0;
	time_t duration;
	bool ret = run_process(duration, exe_dir_get(), argc, argv, ignore_error);
	for(int i=0;i<argc;++i)
		free(const_cast<char*>(argv[i]));
	if (ret)
		g.time_set(g.time_get() + duration);
	return ret;
}

generic::generic(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: emulator(Aname, Aexe_path, Acmd_arg)
{
	exclude_clone_orig = exclude;
}

generic::~generic() {
}

int generic::attrib_run(int x, int y)
{
	choice_bag ch;
	ch.insert(ch.end(), choice("Present or Missing", " Only\tPresent", " Only\tMissing", exclude_missing_effective, 0));
	ch.insert(ch.end(), choice("Parent or Clone", " Only\tParent", " Only\tClone", exclude_clone_effective, 0));
	choice_bag::iterator i = ch.begin();
	int key = ch.run(" " + user_name_get() + " Filters", x, y, ATTRIB_CHOICE_DX, i);
	if (key == EVENT_ENTER) {
		exclude_missing_effective = ch[0].tristate_get();
		exclude_clone_effective = ch[1].tristate_get();
	}
	return key;
}

void generic::attrib_load()
{
	emulator::attrib_load();
	exclude_clone_effective = exclude_clone_orig;
}

void generic::attrib_save()
{
	emulator::attrib_save();
	exclude_clone_orig = exclude_clone_effective;
}

bool generic::attrib_set(const string& value0, const string& value1)
{
	if (emulator::attrib_set(value0, value1))
		return true;
	if (value0 == "clone") {
		if (!tristate(exclude_clone_orig, value1))
			return false;
	} else {
		return false;
	}
	return true;
}

void generic::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	emulator::attrib_get(config_context, section, tag);
	conf_string_set(config_context, section, tag, attrib_compile("clone", tristate(exclude_clone_orig)).c_str());
}

bool generic::filter(const game& g) const
{
	if (!emulator::filter(g))
		return false;
	if (exclude_clone_effective == exclude && g.parent_get()!=0)
			return false;
	if (exclude_clone_effective == exclude_not && g.parent_get()==0)
		return false;
	return true;
}
	
void generic::cache(const game_set& gar, const game& g) const
{
	emulator::cache(gar, g);
}

bool generic::tree_get() const
{
	return exclude_clone_effective == exclude;
}

string generic::type_get() const
{
	return "generic";
}

bool generic::load_cfg(const game_set& gar, bool quiet)
{
	string ref_dir = exe_dir_get();
	config_rom_path = list_abs(list_import(user_rom_path), ref_dir);
	config_alts_path = list_abs(list_import(user_alts_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	return true;
}

bool generic::load_info(game_set& gar)
{
	info_t token = info_token_get();
	while (token!=info_eof) {
		if (token != info_symbol) return false;
		bool isgame = strcmp(info_text_get(), "game")==0 || strcmp(info_text_get(), "emu")==0;
		if (isgame) {
			if (info_token_get() != info_open) return false;
			string game_name;
			string description;
			string manufacturer;
			string year;
			string cloneof;
			token = info_token_get();
			while (token != info_close) {
				if (token != info_symbol)
					return false;
				if (strcmp(info_text_get(), "name")==0) {
					info_t nt = info_token_get();
					if (nt != info_symbol && nt != info_string) return false;
					game_name = user_name_get() + "/" + emu_tolower(info_text_get());
				} else if (strcmp(info_text_get(), "description")==0) {
					if (info_token_get() != info_string) return false;
					description = normalize_menu_string(info_text_get());
				} else if (strcmp(info_text_get(), "manufacturer")==0) {
					if (info_token_get() != info_string) return false;
					manufacturer = info_text_get();
				} else if (strcmp(info_text_get(), "year")==0) {
					info_t yt = info_token_get();
					if (yt != info_symbol && yt != info_string) return false;
					year = info_text_get();
				} else if (strcmp(info_text_get(), "cloneof")==0) {
					info_t ct = info_token_get();
					if (ct != info_symbol && ct != info_string) return false;
					cloneof = user_name_get() + "/" + emu_tolower(info_text_get());
				} else {
					if (info_skip_value() == info_error) return false;
				}
				token = info_token_get();
			}
			if (game_name.length()) {
				game g;
				g.emulator_set(this);
				g.name_set(game_name);
				game_set::const_iterator i = gar.find(g);
				if (i!=gar.end()) {
					if (description.length())
						i->auto_description_set(description);
					if (manufacturer.length())
						(const_cast<game&>(*i)).manufacturer_set(manufacturer);
					if (year.length())
						(const_cast<game&>(*i)).year_set(year);
					if (cloneof.length())
						(const_cast<game&>(*i)).cloneof_set(cloneof);
				} else {
					bool is_systems = (user_name_get() == "MENU_SYSTEMS" || type_get() == "systems");
					string emu_sub_name = g.name_without_emulator_get();
					if (is_systems && emulator_removed_is(emu_sub_name)) {
						// Ignora emulador removido
					} else if (!is_systems) {
						if (description.length())
							g.auto_description_set(description);
						if (manufacturer.length())
							g.manufacturer_set(manufacturer);
						if (year.length())
							g.year_set(year);
						if (cloneof.length())
							g.cloneof_set(cloneof);
						g.size_set(1);
						gar.insert(g);
					}
				}
			}
		} else {
			if (info_skip_value() == info_error)
				return false;
		}
		token = info_token_get();
	}
	return true;
}

bool generic::load_game(const string& xml_dir, game_set& gar, bool quiet)
{
	load_dirlist(gar, list_abs(list_import(user_rom_path), exe_dir_get()), list_import(user_rom_filter), quiet);
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".xml").c_str())), dir_cwd());
	if (access(cpath_export(xml_file), R_OK)==0) {
		log_std(("%s: loading info %s\n", user_name_get().c_str(), cpath_export(xml_file)));
		ifstream f(cpath_export(xml_file), ios::in | ios::binary);
		if (!f) {
			target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
			return false;
		}
		if (!load_xml(f, gar)) {
			f.close();
			target_err("Error reading the '%s' information from file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
			return false;
		}
		f.close();
	} else {
		log_std(("%s: missing info %s\n", user_name_get().c_str(), cpath_export(xml_file)));
	}
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + user_name_get() + ".lst").c_str())), dir_cwd());
	if (access(cpath_export(info_file), R_OK)==0) {
		log_std(("%s: loading info %s\n", user_name_get().c_str(), cpath_export(info_file)));
		ifstream f(cpath_export(info_file), ios::in | ios::binary);
		if (!f) {
			target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(info_file));
			return false;
		}
		info_init(info_ext_get, info_ext_unget, &f);
		if (!load_info(gar)) {
			info_done();
			f.close();
			target_err("Error reading the '%s' information from file '%s' at row %d column %d.\n", user_name_get().c_str(), cpath_export(info_file), info_row_get()+1, info_col_get()+1);
			return false;
		}
		info_done();
		f.close();
	} else {
		log_std(("%s: missing info %s\n", user_name_get().c_str(), cpath_export(info_file)));
	}
	return true;
}

bool generic::load_software(game_set&, bool quiet)
{
	return true;
}

bool generic::is_empty() const
{
	return false;
}

bool generic::is_present() const
{
	if (user_exe_path.length()==0)
		return true;
	return emulator::is_present();
}

bool generic::is_runnable() const
{
	if (user_exe_path.length()==0)
		return false;
	return emulator::is_runnable();
}

bool generic::run(const game& g, const game* bios, unsigned orientation, bool set_difficulty, difficulty_t difficulty, bool set_attenuation, int attenuation, bool ignore_error) const
{
	if (user_exe_path.length()==0)
		return false;
	return emulator::run(g, bios, orientation, set_difficulty, difficulty, set_attenuation, attenuation, ignore_error);
}

systems::systems(const string& Aname, const string& Aexe_path, const string& Acmd_arg)
	: generic(Aname, Aexe_path, Acmd_arg)
{
}

void systems::attrib_get(adv_conf* config_context, const char* section, const char* tag)
{
	conf_string_set(config_context, section, tag, ("missing " + tristate(exclude_missing_orig)).c_str());
	conf_string_set(config_context, section, tag, ("clone " + tristate(exclude_clone_orig)).c_str());
}

void systems::cache(const game_set& gar, const game& g) const
{
	g.flag_set(gar.is_tree_rom_of_present(g.name_get(), (merge_t)merge_no), game::flag_tree_present);
}

string systems::type_get() const
{
	return "systems";
}

bool systems::load_cfg(const game_set& gar, bool quiet)
{
	string ref_dir = exe_dir_get();
	config_alts_path = list_abs(list_import(user_alts_path), ref_dir);
	config_flyer_path = list_abs(list_import(user_flyer_path), ref_dir);
	config_cabinet_path = list_abs(list_import(user_cabinet_path), ref_dir);
	config_marquee_path = list_abs(list_import(user_marquee_path), ref_dir);
	config_title_path = list_abs(list_import(user_title_path), ref_dir);
	config_icon_path = list_abs(list_import(user_icon_path), ref_dir);
	return true;
}

bool systems::load_game(const string& xml_dir, game_set& gar, bool quiet)
{
	string xml_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + "systems.xml").c_str())), dir_cwd());
	if (access(cpath_export(xml_file), R_OK)==0) {
		log_std(("%s: loading info %s\n", user_name_get().c_str(), cpath_export(xml_file)));
		ifstream f(cpath_export(xml_file), ios::in | ios::binary);
		if (!f) {
			target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
			return false;
		}
		if (!generic::load_xml(f, gar)) {
			f.close();
			target_err("Error reading the '%s' information from file '%s'.\n", user_name_get().c_str(), cpath_export(xml_file));
			return false;
		}
		f.close();
	} else {
		log_std(("%s: missing info %s\n", user_name_get().c_str(), cpath_export(xml_file)));
	}
	string info_file = path_abs(path_import(file_config_file_home((slash_add(xml_dir) + "systems.lst").c_str())), dir_cwd());
	if (access(cpath_export(info_file), R_OK)==0) {
		log_std(("%s: loading info %s\n", user_name_get().c_str(), cpath_export(info_file)));
		ifstream f(cpath_export(info_file), ios::in | ios::binary);
		if (!f) {
			target_err("Error opening the '%s' information file '%s'.\n", user_name_get().c_str(), cpath_export(info_file));
			return false;
		}
		info_init(info_ext_get, info_ext_unget, &f);
		if (!generic::load_info(gar)) {
			info_done();
			f.close();
			target_err("Error reading the '%s' information from file '%s' at row %d column %d.\n", user_name_get().c_str(), cpath_export(info_file), info_row_get()+1, info_col_get()+1);
			return false;
		}
		info_done();
		f.close();
	} else {
		log_std(("%s: missing info %s\n", user_name_get().c_str(), cpath_export(info_file)));
	}
	return true;
}
