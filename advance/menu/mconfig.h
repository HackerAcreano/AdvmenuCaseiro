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

#ifndef __MCONFIG_H
#define __MCONFIG_H
#include "game.h"
#include "category.h"
#include "emulator.h"
#include "choice.h"
#include "conf.h"
#include "layout.h"
#include "favlist.h"
#include "textview.h"
#include <list>
#define ADV_COPY \
	"AdvMenuPLUS - Copyright (C) 2027 by GD Games\nAdvanceMENU - Copyright (C) 2027 by GD Games\n"

enum clip_mode_t {
	clip_none,
	clip_single,
	clip_singleloop,
	clip_multi,
	clip_multiloop,
	clip_multiloopall
};

enum listsort_t {
	sort_by_name,
	sort_by_root_name,
	sort_by_time,
	sort_by_year,
	sort_by_manufacturer,
	sort_by_type,
	sort_by_size,
	sort_by_session,
	sort_by_res,
	sort_by_info,
	sort_by_timepersession,
	sort_by_emulator
};

inline bool sort_by_root_name_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_leveldesc_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_name_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_manufacturer_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_manufacturer_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_year_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_year_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_res_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_res_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_time_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_time_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_session_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_session_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_timepersession_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_timepersession_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_type_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_type_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_size_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_size_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_info_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_info_less, pgame_by_desc_less, pgame_by_name_less);
}

inline bool sort_by_emulator_func(const game* A, const game* B)
{
	return pgame_combine_less(A, B, pgame_by_emulator_less, pgame_by_leveldesc_less, pgame_by_desc_less);
}

typedef bool (*pgame_sort_func)(const game*, const game*);
typedef std::set<const game*, pgame_sort_func> pgame_sort_set;

enum listmode_t {
	mode_list = 1,
	mode_tile_tiny = 2,
	mode_tile_small = 4,
	mode_tile_normal = 8,
	mode_tile_big = 16,
	mode_tile_enormous = 32,
	mode_tile_giant = 64,
	mode_full = 128,
	mode_full_mixed = 256,
	mode_tile_icon = 512,
	mode_tile_marquee = 1024,
	mode_list_mixed = 2048,
	mode_text = 4096,
	mode_custom = 8192
};

enum listpreview_t {
	preview_snap = 1,
	preview_flyer = 2,
	preview_cabinet = 4,
	preview_icon = 8,
	preview_marquee = 16,
	preview_title = 32
};

enum saver_t {
	saver_snap,
	saver_play,
	saver_flyer,
	saver_cabinet,
	saver_title,
	saver_off
};

enum idle_exit_t {
	idle_exit_normal,
	idle_exit_shutdown,
};

enum restore_t {
	restore_none,
	restore_exit,
	restore_idle
};

enum exit_t {
	exit_none,
	exit_normal,
	exit_shutdown,
	exit_all
};

struct script {
	std::string name;
	std::string text;
	script(const std::string& Aname, const std::string& Atext) : name(Aname), text(Atext) { }
};

typedef std::list<script> script_container;

struct pos_selected {
	std::string name;
	int base;
	int rel;
	pos_selected(const std::string& A) : name(A) { base=0; rel= 0; }
};

typedef std::list<pos_selected*> ppos_selected_container;

class config_emulator_state {
	bool sort_set_orig;
	listsort_t sort_orig;
	bool sort_set_effective;
	listsort_t sort_effective;
	bool mode_set_orig;
	listmode_t mode_orig;
	bool mode_set_effective;
	listmode_t mode_effective;
	bool preview_set_orig;
	listpreview_t preview_orig;
	bool preview_set_effective;
	listpreview_t preview_effective;
	bool include_type_set_orig;
	category_container include_type_orig;
	bool include_type_set_effective;
	category_container include_type_effective;
	bool merge_set_orig;
	merge_t merge_orig;
	bool merge_set_effective;
	merge_t merge_effective;
	bool resetgame_set_unique;
	bool resetgame_unique;

public:
	bool load(adv_conf* config_context, const std::string& section);
	void save(adv_conf* config_context, const std::string& section);
	void restore_load();
	void restore_save();
	listsort_t sort_get();
	listmode_t mode_get();
	listpreview_t preview_get();
	const category_container& include_type_get();
	bool merge_has();
	merge_t merge_get();
	void merge_set(merge_t A);
	void merge_unset();
	bool sort_has();
	bool mode_has();
	bool preview_has();
	bool include_type_has();
	bool resetgame_has();
	void sort_unset();
	void mode_unset();
	void preview_unset();
	void include_type_unset();
	void sort_set(listsort_t A);
	void mode_set(listmode_t A);
	void preview_set(listpreview_t A);
	void include_type_set(const category_container& A);
	bool resetgame_get();
};

class config_state {
	bool load_game(const std::string& name, const std::string& type, const std::string& time, const std::string& session, const std::string& desc);
	bool load_iterator_game(adv_conf* config_context, const std::string& tag);
	bool load_iterator_import(adv_conf* config_context, const std::string& tag, void (config_state::*set)(const game&, const std::string&), bool opt_verbose);
	bool load_iterator_script(adv_conf* config_context, const std::string& tag);
	void import_desc(const game& g, const std::string& text);
	void import_info(const game& g, const std::string& text);
	void import_type(const game& g, const std::string& text);
	emulator* sub_emu;
	listsort_t default_sort_orig;
	listsort_t default_sort_effective;
	listmode_t default_mode_orig;
	listmode_t default_mode_effective;
	listpreview_t default_preview_orig;
	listpreview_t default_preview_effective;
	std::string default_include_favorites_orig;
	std::string default_include_favorites_effective;
	category_container default_include_type_orig;
	category_container default_include_type_effective;
	emulator_container include_emu_orig;
	emulator_container include_emu_effective;
	bool default_resetgame_unique;
	bool resetexit;

public:
	listsort_t sort_get();
	listmode_t mode_get();
	listpreview_t preview_get();
	const std::string& include_favorites_get() { return default_include_favorites_effective; }
	const category_container& include_type_get();
	bool resetgame_get(const game*);
	bool resetexit_get();
	void sort_set(listsort_t A);
	void mode_set(listmode_t A);
	merge_t merge_get();
	void merge_set(merge_t A);
	bool rem_selected;
	ppos_selected_container rem_pos;
	std::string namepos_get();
	void menu_pos_get(int& base, int& rel);
	void menu_pos_set(int& base, int& rel);
	int menu_base_get();
	int menu_rel_get();
	std::string list_pre;
	std::string emu_pre;
	void preview_set(listpreview_t A);
	void include_favorites_set(const std::string& A) { default_include_favorites_effective = A; }
	void include_type_set(const category_container& A);
	void sub_disable();
	void sub_enable();
	bool sub_has() { return sub_emu != 0; }
	config_emulator_state& sub_get() { return sub_emu->config_get(); }
	void include_emu_set(const emulator_container& A);
	const emulator_container& include_emu_get();
	game_set gar;
	pemulator_container emu;
	pemulator_container emu_active;
	emulator* current_emu;
	playout_container lay_cont;
	pfavorites_container favorites;
	pcategory_container type;
	bool lock_orig;
	bool lock_effective;
	unsigned video_sizex;
	unsigned video_sizey;
	std::string video_font_path;
	int video_fontx;
	int video_fonty;
	double video_gamma;
	double video_brightness;
	unsigned video_orientation_orig;
	unsigned video_orientation_effective;
	difficulty_t difficulty_orig;
	difficulty_t difficulty_effective;
	bool preview_fast;
	double preview_expand;
	std::string preview_default;
	std::string preview_default_snap;
	std::string preview_default_flyer;
	std::string preview_default_cabinet;
	std::string preview_default_icon;
	std::string preview_default_marquee;
	std::string preview_default_title;
	std::string mame_history;
	std::string mame_info;
	std::string xml_dir;
	clip_mode_t clip_mode;
	unsigned icon_space;
	unsigned menu_base_orig;
	unsigned menu_rel_orig;
	unsigned menu_base_effective;
	unsigned menu_rel_effective;
	bool alpha_mode;
	unsigned mode_skip_mask;
	unsigned idle_start_first;
	unsigned idle_start_rep;
	unsigned idle_saver_first;
	unsigned idle_saver_rep;
	saver_t idle_saver_type;
	unsigned idle_exit_time;
	idle_exit_t idle_exit_type;
	unsigned repeat;
	unsigned repeat_rep;
	bool disable_special;
	merge_t merge;
	exit_t exit_mode;
	std::string sound_foreground_begin;
	std::string sound_foreground_end;
	std::string sound_foreground_key;
	std::string sound_foreground_start;
	std::string sound_foreground_stop;
	std::string sound_background_begin;
	std::string sound_background_end;
	std::string sound_background_start;
	std::string sound_background_stop;
	std::string sound_background_loop;
	std::string sound_background_loop_dir;
	restore_t restore;
	bool quiet;
	unsigned mode_mask;
	path_container sound_background;
	unsigned preview_mask;
	const game* current_game;
	const game* current_clone;
	std::string fast;
	resource current_backdrop;
	resource current_sound;
	unsigned ui_translucency;
	std::string ui_back;
	std::string ui_help;
	std::string ui_exit;
	std::string ui_startup;
	unsigned ui_left;
	unsigned ui_right;
	unsigned ui_top;
	unsigned ui_bottom;
	bool favorites_filtertype;
	std::string favorites_dir;
	bool security_exit;
	bool ui_top_bar;
	bool ui_bottom_bar;
	std::string ui_gamemsg;
	saver_t ui_gamesaver;
	std::string ui_game;
	bool console_mode;
	bool menu_key;
	std::string script_menu;
	std::string script_error;
	script_container script_bag;
	config_state();
	~config_state();
	bool load(adv_conf* config_context, bool opt_verbose);
	bool save(adv_conf* config_context) const;
	bool save_favorites() const;
	void restore_load();
	void restore_save();
	void restore_save_default();
	static void conf_register(adv_conf* config_context);
	static void conf_default(adv_conf* config_context);
	static void conf_register_custom(adv_conf* config_context);
	bool load_custom(adv_conf* config_context, const std::string& nombre_emulador);
	bool menu_systems_activated;	
	pmenu_systems menu_systems;
	std::string screenscraper_user;
	std::string screenscraper_password;
	std::string system_theme_folder;
	std::string system_backgrounds_folder;
	std::string system_marquees_folder;
	std::string system_theme_selected;
	std::string system_background_selected;
	std::string system_marquee_selected;
	std::string system_numerar_lista;
};

class config_import {
	std::string type;
	std::string emulator;
	std::string file;
	std::string section;
	void import_catver(game_set& gar, config_state& config, void (config_state::*set)(const game&, const std::string& text));
	void import_catlist(game_set& gar, config_state& config, void (config_state::*set)(const game&, const std::string& text));
	void import_mac(game_set& gar, config_state& config, void (config_state::*set)(const game&, const std::string& text));
	void import_nms(game_set& gar, config_state& config, void (config_state::*set)(const game&, const std::string& text));
public:
	config_import(const std::string Atype, const std::string Aemulator,  const std::string Afile,  const std::string Asection);
	void import(game_set& gar, config_state& config, void (config_state::*set)(const game&, const std::string& text));
};

enum align_t {
	left,
	right,
	center
};

bool config_split_custom(const std::string& s, std::string& a0);
bool config_split_custom(const std::string& s, std::string& a0, std::string& a1);
bool config_split_custom(const std::string& s, std::string& a0, std::string& a1, std::string& a2);
bool config_split_custom(const std::string& s, std::string& a0, std::string& a1, std::string& a2, std::string& a3);
void invertir_colores(std::string& s, std::string& color);
std::string emulator_name_exibition_get(const std::string& emu_name);
std::string theme_name_exibition_get(const std::string& folder);
std::string background_name_exibition_get(const std::string& folder);
std::string marquee_name_exibition_get(const std::string& folder);
void system_setting_set(adv_conf* context, const std::string& tag, const std::string& val);
bool emulator_removed_is(const std::string& emu_name);
bool emulator_removed_set(const std::string& emu_name, bool removed);

#endif
