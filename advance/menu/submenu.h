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

#ifndef __SUBMENU_H
#define __SUBMENU_H
#include "mconfig.h"

// NOVO: true depois que run_settema() recarregou os layouts. O laco principal
// (run_sub em mm.cc) consome o flag para iniciar clipes/som do menu novo.
extern bool theme_reload_pending;

// NOVO: definido em menu.cc. Enquanto false, o proximo run_menu_layout faz uma
// passada extra de redesenho antes de esperar tecla (a mesma da abertura do
// programa e da troca de emulador). run_settema() zera para o tema novo sair
// completo no primeiro quadro.
extern bool LoopCheck;

bool layout_read(config_state& rs, const std::string& custom_path);
bool layouts_load(config_state& rs);
void run_help(config_state& rs);
int run_volume(config_state& rs);
int run_reboot(config_state& rs);
int run_selectheme(config_state& rs);
int run_selectresolution(config_state& rs);        // NOVO: trocar resolucao de tela
int run_mudar_ordem_emuladores(config_state& rs);  // NOVO: mudar ordem dos emuladores (SYSTEMS.xml)
int run_togglehidedesktop(config_state& rs);       // NOVO: ativar / desativar bloqueio de desktop
int run_switchvideomode(config_state& rs);         // NOVO: alternar fullscreen / janela
int run_selecthememenu(config_state& rs);
int run_selecbackground(config_state& rs);
int run_selecmarquee(config_state& rs);
std::string get_system_theme_folder(const config_state& rs);
std::string get_system_backgrounds_folder(const config_state& rs);
std::string get_system_marquees_folder(const config_state& rs);
int run_settema(config_state& rs, const std::string& s, const std::string& target_theme_root = "");
int run_settemamenu(config_state& rs, const std::string& s);
int run_setbackground(config_state& rs, const std::string& s);
int run_setmarquee(config_state& rs, const std::string& s);
int run_scraper(config_state& rs);
int run_scrappermenu(config_state& rs);
void run_restart_advmenu();
bool advmenu_restart_requested();
void advmenu_restart_execute();
bool advmenu_is_restart();
void advmenu_set_is_restart(bool val);
void advmenu_restart_countdown(const std::string& title, const std::string& message, const std::string& subtext, int seconds = 5);
int run_testjoy(config_state& rs);
int remover_emu(config_state& rs);
int run_sort(config_state& rs);
void run_exclude(config_state& rs);
int run_type(config_state& rs);
void run_type_next(config_state& rs);
int run_type_move(config_state& rs);
int run_favorites(config_state& rs);
void run_favorites_next(config_state& rs);
int run_favorites_move(config_state& rs);
void run_clone(config_state& rs);
int run_command(config_state& rs);
int run_emu(config_state& rs);
void run_emu_next(config_state& rs);
void run_emu_pre(config_state& rs);
emulator* run_emu_select(config_state& rs);
int run_submenu(config_state& rs);
void run_runinfo(config_state& rs);
void run_calib(config_state& rs);
int run_difficulty(config_state& rs);
void run_stat(config_state& rs);
int run_exit(config_state& rs);
void run_subInfohistory(config_state& rs);

#define FIRST_CHOICE_X (int_dx_get()/20)
#define FIRST_CHOICE_Y (int_dy_get()/15)
#define SECOND_CHOICE_X (FIRST_CHOICE_X + int_font_dx_get()*2)
#define SECOND_CHOICE_Y (FIRST_CHOICE_Y + int_font_dx_get()*2) + 40
#define THIRD_CHOICE_X (SECOND_CHOICE_X + int_font_dx_get()*2)
#define THIRD_CHOICE_Y (SECOND_CHOICE_Y + int_font_dx_get()*2)
#define FOURTH_CHOICE_X (THIRD_CHOICE_X + int_font_dx_get()*2)
#define FOURTH_CHOICE_Y (THIRD_CHOICE_Y + int_font_dx_get()*2)

#endif
