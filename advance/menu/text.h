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

#ifndef __TEXT_H
#define __TEXT_H
#include "resource.h"
#include "event.h"
#include "color.h"
#include "conf.h"
#include "bitmap.h"
#include "font.h"
#include <stdlib.h>
#include <time.h>
#include <string>
#include <iostream>

void int_reg(adv_conf* config_context);
void int_unreg();
bool int_load(adv_conf* config_context);
bool int_init(unsigned video_sizex, unsigned video_sizey);
void int_font_clear();
void int_done();
bool int_set(double gamma, double brightness, unsigned idle_0, unsigned idle_0_rep, unsigned idle_1, unsigned idle_1_rep, unsigned idle_exit_time, bool backdrop_fast, unsigned translucency, bool disable_special);
void int_unset(bool reset_video_mode);
bool int_enable_font_custom(int fontx, int fonty, const std::string& font, unsigned orientation);
bool int_enable_font_info(adv_font* &font, int fontx, int fonty, const std::string& fontpath, unsigned orientation);
void int_disable_font_info(adv_font* font);
bool int_enable(int fontx, int fonty, const std::string& font, unsigned orientation);
void int_disable();
void int_unplug();
void int_plug();
void* int_save();
void int_restore(void* buffer);
bool int_image(const std::string& file, unsigned& scale_x, unsigned& scale_y);
void int_clear(const adv_color_rgb& color);
void int_clear(int x, int y, int dx, int dy, const adv_color_rgb& color);
void int_clear_alpha(int x, int y, int dx, int dy, const adv_color_rgb& color);
void int_box(int x, int y, int dx, int dy, int width, const adv_color_rgb& color);
void int_rotate(int& x, int& y, int& dx, int& dy);
void int_invrotate(int& x, int& y, int& dx, int& dy);
unsigned int_put_width(char c);
unsigned int_put_width(const std::string& s);
unsigned int_put_info_width(adv_font* font, char c);
unsigned int_put_info_width(adv_font* font, const std::string& s);
void int_put(int x, int y, char c, const int_color& color);
void int_put(int x, int y, const std::string& s, const int_color& color);
void int_put_filled(int x, int y, int dx, const std::string& s, const int_color& color);
void int_put_special(bool& in, int x, int y, int dx, const std::string& s, const int_color& c0, const int_color& c1, const int_color& c2);
void int_put_alpha(int x, int y, char c, const int_color& color);
void int_put_alpha(int x, int y, const std::string& s, const int_color& color);
void int_put_info_alpha(adv_font* font, int x, int y, char c, const int_color& color);
void int_put_info_alpha(adv_font* font, int x, int y, const std::string& s, const int_color& color);
void int_put_filled_alpha(int x, int y, int dx, const std::string& s, const int_color& color);
void int_put_special_alpha(bool& in, int x, int y, int dx, const std::string& s, const int_color& c0, const int_color& c1, const int_color& c2);
unsigned int_put(int x, int y, int dx, const std::string& s, const int_color& color);
unsigned int_put_alpha(int x, int y, int dx, const std::string& s, const int_color& color);
unsigned int_put_right(int x, int y, int dx, const std::string& s, const int_color& color);
unsigned int_put_right_alpha(int x, int y, int dx, const std::string& s, const int_color& color);
void int_backdrop_init(const int_color& back_color, const int_color& back_box_color, unsigned Amac, unsigned Ainc, unsigned Aoutline, unsigned Acursor, double expand_factor, bool multiclip);
void int_backdrop_done();
void int_backdrop_pos(int index, int x, int y, int dx, int dy);
void int_backdrop_pulse_set(int index, bool state);
// NOVO: amplitude do pulso (1 = padrao, 2 = dobro, 3 = triplo...).
// Atua sobre marque_pulse e icon_pulse.
void int_backdrop_pulse_size_set(int size);
// NOVO: marca a celula como parte de um carrossel (icon_carousel /
// marquee_carousel). Celulas de carrossel sempre carregam a imagem, mesmo
// durante a rolagem rapida da lista.
void int_backdrop_carousel_set(int index, bool state);
// NOVO: marca a celula como spinner (imagem fixa que da um leve pulso
// horizontal/vertical, sem mudar de tamanho, a cada rolagem da lista).
// Deve ser chamada DEPOIS de int_backdrop_pos() da mesma celula.
void int_backdrop_spinner_set(int index, bool vertical);
// NOVO: dispara (ou reinicia) o movimento de todos os spinners.
void int_backdrop_spinner_kick();
// NOVO: tamanho do deslocamento do spinner (1 = padrao, 2 = dobro, 3 = triplo...).
// Aceita valores decimais (ex.: 1.5). Menor que 1 vira 1.
void int_backdrop_spinner_pulse_set(double size);
// NOVO: borda cintilante ao redor de um retangulo (tema: opcao list_cintilar,
// usada no jogo selecionado da lista de texto). Mesmo efeito do cursor das
// imagens: a cada ~50 ms a borda alterna entre color.foreground e
// color.background. Coordenadas logicas (as mesmas de int_put/int_clear).
// Deve ser chamada a cada quadro, depois de desenhar a lista; enabled = false
// remove a borda.
void int_list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width, const int_color& color);
void int_list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width);
// NOVO: define a cor da borda cintilante (list_cintilar_color).
void int_list_cintilar_color_set(const int_color& color);
const int_color& int_list_cintilar_color_get();
void list_cintilar_color(const int_color& color);
void list_cintilar_color(const std::string& color_str);
void int_backdrop_set(int index, const resource& res, bool highlight, unsigned aspectx, unsigned aspecty);
void int_backdrop_clear(int index, bool highlight);
void int_backdrop_redraw_all();
bool int_clip(const std::string& file, bool loop);
void int_clip_set(int index, const resource& res, unsigned aspectx, unsigned aspecty, bool restart);
void int_clip_clear(int index);
void int_clip_clear_all();
void int_clip_start(int index);
bool int_clip_is_active(int index);
void int_clip_start_emu(const std::string& file, bool loop);
void int_update(bool progressive = true);
unsigned int_update_pre(bool progressive = false);
void int_update_post(unsigned y = 0);
unsigned int_event_get(bool update_background = true);
bool int_event_waiting();
unsigned int_event_clear();
void int_idle_time_reset();
void int_idle_0_enable(bool state);
void int_idle_1_enable(bool state);
int int_font_dx_get();
int int_font_dx_get(const std::string& s);
int int_font_dy_get();
int int_dx_get();
int int_dy_get();
int int_font_info_dx_get(adv_font* font);
int int_font_info_dx_get(adv_font* font, const std::string& s);
int int_font_info_dy_get(adv_font* font);
void usar_fuente(adv_font* font);
bool int_enable_font_lay(adv_font* &font, int fontx, int fonty, const std::string& fontpath, unsigned orientation);
void int_disable_font();
int size_win_sort(int x, int y, int dx, int dy);
void int_enable_orientation(unsigned orientation);

// =============================================================================
// NOVO: reposiciona a janela do frontend no centro da area util do monitor.
//
// So tem efeito quando o driver de video esta em modo janela
// (VIDEO_DRIVER_FLAGS_OUTPUT_WINDOW). Em fullscreen nao faz nada.
//
// A chamada e' feita automaticamente por int_set() logo apos
// video_mode_set(), mas a funcao pode ser chamada de fora (ex.: submenu)
// se algum dia for necessario reposicionar a janela em tempo de execucao.
// =============================================================================
void int_center_window();

#endif
