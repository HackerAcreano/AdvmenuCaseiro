/*
 * This file is part of the AdvMenuPLUS project.
 * 
 * Copyright (C) daesdae 2014 <daesdae@hotmail.com>
 * 
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _LAYOUT_H_
#define _LAYOUT_H_
#include <list>
#include <string>
#include "file.h"

class layout {
	std::string name;
	layout();
protected:
	std::string custom_background_path;
	std::string custom_spinner_path;       // NOVO: imagem fixa que da um leve pulso ao rolar a lista
	std::string custom_spinner_pos_size;   // NOVO: "x y dx dy" do spinner
	std::string custom_spinner_sentido;    // NOVO: "horizontal" ou "vertical"
	std::string custom_spinner_pulse;      // NOVO: tamanho do deslocamento do spinner (1 = padrao)
	std::string custom_help_path;
	std::string custom_start_path;
	std::string custom_font_path;
	std::string custom_list_pos_size;
	std::string custom_scroll_pos_size;
	std::string custom_list_cols;
	std::string custom_list_rows;
	std::string custom_list_diagonal;
	std::string custom_list_selected_pos;
	std::string custom_list_align;
	std::string custom_color_font;
	std::string custom_color_font_select;
	std::string custom_color_scroll;
	std::string custom_font_size;
	std::string custom_win_snaps;
	std::string custom_win_flyers;
	std::string custom_win_cabinets;
	std::string custom_bolinha;
	std::string custom_win_icons;
	std::string custom_win_marquees;
	std::string custom_icon_carousel;      // NOVO: carrossel de icones
	std::string custom_marquee_carousel;   // NOVO: carrossel de marquees
	std::string custom_snap_carousel;      // NOVO: carrossel de snaps
	std::string custom_flyer_carousel;     // NOVO: carrossel de flyers
	std::string custom_cabinet_carousel;   // NOVO: carrossel de cabinets
	std::string custom_title_carousel;     // NOVO: carrossel de titles
	std::string custom_marque_pulse;       // Pulso suave na imagem selecionada de marquee
	std::string custom_marquee_pulse;      // Alias para marque_pulse
	std::string custom_icon_pulse;         // Pulso suave na imagem selecionada de icone
	std::string custom_snap_pulse;         // Pulso suave na imagem selecionada de snap
	std::string custom_flyer_pulse;        // Pulso suave na imagem selecionada de flyer
	std::string custom_cabinet_pulse;      // Pulso suave na imagem selecionada de cabinet
	std::string custom_title_pulse;        // Pulso suave na imagem selecionada de title
	std::string custom_size_pulse;         // NOVO: amplitude do pulso (1 = padrao)
	std::string custom_list_cintilar;      // NOVO: "true"/"false" - borda cintilante ao redor do jogo selecionado na lista
	std::string custom_list_cintilar_color;// NOVO: cor do cintilar ("none", "RRGGBB", "cor1 cor2", "R G B" etc.)
	std::string custom_win_titles;
	std::string custom_win_color;
	std::string custom_bar_info_1;
	std::string custom_bar_info_1_text;
	std::string custom_bar_info_1_color;
	std::string custom_bar_info_1_font;
	std::string custom_bar_info_1_align;
	std::string custom_bar_info_2;
	std::string custom_bar_info_2_text;
	std::string custom_bar_info_2_color;
	std::string custom_bar_info_2_font;
	std::string custom_bar_info_2_align;
	std::string custom_bar_info_3;
	std::string custom_bar_info_3_text;
	std::string custom_bar_info_3_color;
	std::string custom_bar_info_3_font;
	std::string custom_bar_info_3_align;
	std::string custom_bar_info_4;
	std::string custom_bar_info_4_text;
	std::string custom_bar_info_4_color;
	std::string custom_bar_info_4_font;
	std::string custom_bar_info_4_align;
	std::string custom_bar_info_5;
	std::string custom_bar_info_5_text;
	std::string custom_bar_info_5_color;
	std::string custom_bar_info_5_font;
	std::string custom_bar_info_5_align;
	std::string custom_bar_info_6;
	std::string custom_bar_info_6_text;
	std::string custom_bar_info_6_color;
	std::string custom_bar_info_6_font;
	std::string custom_bar_info_6_align;
	std::string custom_bar_info_7;
	std::string custom_bar_info_7_text;
	std::string custom_bar_info_7_color;
	std::string custom_bar_info_7_font;
	std::string custom_bar_info_7_align;
	std::string custom_bar_info_8;
	std::string custom_bar_info_8_text;
	std::string custom_bar_info_8_color;
	std::string custom_bar_info_8_font;
	std::string custom_bar_info_8_align;
	std::string custom_bar_info_9;
	std::string custom_bar_info_9_text;
	std::string custom_bar_info_9_color;
	std::string custom_bar_info_9_font;
	std::string custom_bar_info_9_align;
	std::string custom_bar_info_10;
	std::string custom_bar_info_10_text;
	std::string custom_bar_info_10_color;
	std::string custom_bar_info_10_font;
	std::string custom_bar_info_10_align;
	std::string custom_bar_info_10_colorx;
	std::string custom_background_color;
	std::string custom_menu_font_path;
	std::string custom_menu_font_size;
	std::string custom_menu_font_color;
	std::string custom_menu_font_select_color;
	std::string custom_menu_title_color;
	std::string custom_video_orientation;
	
public:
	layout(const std::string& Aname);
	~layout();
	const std::string& name_get() const { return name; }
	void custom_background_path_set(const std::string& A);// { custom_background_path = A; }
	const std::string& custom_background_path_get() const { return custom_background_path; }

	// NOVO: spinner. Formato no AMP:
	//   spinner          = caminho_da_imagem.png      (igual a background_image_path)
	//   spinner_pos_size = "x y dx dy"
	//   spinner_sentido  = horizontal | vertical
	//   spinner_pulse    = 1, 2, 3...  (tamanho do deslocamento; 1 = padrao)
	void custom_spinner_path_set(const std::string& A);
	const std::string& custom_spinner_path_get() const { return custom_spinner_path; }
	void custom_spinner_pos_size_set(const std::string& A) { custom_spinner_pos_size = A; }
	const std::string& custom_spinner_pos_size_get() const { return custom_spinner_pos_size; }
	void custom_spinner_sentido_set(const std::string& A) { custom_spinner_sentido = A; }
	const std::string& custom_spinner_sentido_get() const { return custom_spinner_sentido; }
	void custom_spinner_pulse_set(const std::string& A) { custom_spinner_pulse = A; }
	const std::string& custom_spinner_pulse_get() const { return custom_spinner_pulse; }

	void custom_help_path_set(const std::string& A);// { custom_help_path = A; }
	const std::string& custom_help_path_get() const { return custom_help_path; }
	void custom_start_path_set(const std::string& A);// { custom_start_path = A; }
	const std::string& custom_start_path_get() const { return custom_start_path; }
	void custom_font_path_set(const std::string& A);// { custom_font_path = A; }
	const std::string& custom_font_path_get() const { return custom_font_path; }
	void custom_list_pos_size_set(const std::string& A) { custom_list_pos_size = A; }
	const std::string& custom_list_pos_size_get() const { return custom_list_pos_size; }
	void custom_scroll_pos_size_set(const std::string& A) { custom_scroll_pos_size = A; }
	const std::string& custom_scroll_pos_size_get() const { return custom_scroll_pos_size; }
	void custom_list_cols_set(const std::string& A) { custom_list_cols = A; }
	const std::string& custom_list_cols_get() const { return custom_list_cols; }
	void custom_list_rows_set(const std::string& A) { custom_list_rows = A; }
	const std::string& custom_list_rows_get() const { return custom_list_rows; }
	void custom_list_diagonal_set(const std::string& A) { custom_list_diagonal = A; }
	const std::string& custom_list_diagonal_get() const { return custom_list_diagonal; }
	void custom_list_selected_pos_set(const std::string& A) { custom_list_selected_pos = A; }
	const std::string& custom_list_selected_pos_get() const { return custom_list_selected_pos; }
	void custom_list_align_set(const std::string& A) { custom_list_align = A; }
	const std::string& custom_list_align_get() const { return custom_list_align; }
	void custom_color_font_set(const std::string& A) { custom_color_font = A; }
	const std::string& custom_color_font_get() const { return custom_color_font; }
	void custom_color_font_select_set(const std::string& A) { custom_color_font_select = A; }
	const std::string& custom_color_font_select_get() const { return custom_color_font_select; }
	void custom_color_scroll_set(const std::string& A) { custom_color_scroll = A; }
	const std::string& custom_color_scroll_get() const { return custom_color_scroll; }
	void custom_font_size_set(const std::string& A) { custom_font_size = A; }
	const std::string& custom_font_size_get() const { return custom_font_size; }
	void custom_win_snaps_set(const std::string& A) { custom_win_snaps = A; }
	const std::string& custom_win_snaps_get() const { return custom_win_snaps; }
	void custom_win_flyers_set(const std::string& A) { custom_win_flyers = A; }
	const std::string& custom_win_flyers_get() const { return custom_win_flyers; }
	void custom_win_cabinets_set(const std::string& A) { custom_win_cabinets = A; }
	const std::string& custom_bolinha_get() const { return custom_bolinha; }
	void custom_bolinha_set(const std::string& A) { custom_bolinha = A; }
	const std::string& custom_win_cabinets_get() const { return custom_win_cabinets; }
	void custom_win_icons_set(const std::string& A) { custom_win_icons = A; }
	const std::string& custom_win_icons_get() const { return custom_win_icons; }
	void custom_win_marquees_set(const std::string& A) { custom_win_marquees = A; }
	const std::string& custom_win_marquees_get() const { return custom_win_marquees; }

	// NOVO: carrossel de marquees.
	// Formato no AMP:
	//   marquee_carousel = "x1 y1 dx1 dy1 | x2 y2 dx2 dy2 | ... | xN yN dxN dyN"
	// A posicao do meio (N/2) mostra o jogo selecionado; as demais
	// mostram os jogos anteriores/posteriores da lista atual.
	void custom_marquee_carousel_set(const std::string& A) { custom_marquee_carousel = A; }
	const std::string& custom_marquee_carousel_get() const { return custom_marquee_carousel; }

	// NOVO: carrossel de icones.
	void custom_icon_carousel_set(const std::string& A) { custom_icon_carousel = A; }
	const std::string& custom_icon_carousel_get() const { return custom_icon_carousel; }

	// NOVO: carrossel de snaps.
	void custom_snap_carousel_set(const std::string& A) { custom_snap_carousel = A; }
	const std::string& custom_snap_carousel_get() const { return custom_snap_carousel; }

	// NOVO: carrossel de flyers.
	void custom_flyer_carousel_set(const std::string& A) { custom_flyer_carousel = A; }
	const std::string& custom_flyer_carousel_get() const { return custom_flyer_carousel; }

	// NOVO: carrossel de cabinets.
	void custom_cabinet_carousel_set(const std::string& A) { custom_cabinet_carousel = A; }
	const std::string& custom_cabinet_carousel_get() const { return custom_cabinet_carousel; }

	// NOVO: carrossel de titles.
	void custom_title_carousel_set(const std::string& A) { custom_title_carousel = A; }
	const std::string& custom_title_carousel_get() const { return custom_title_carousel; }

	// Tokens de animacao no tema: "true" ativa e "none" desativa.
	void custom_marque_pulse_set(const std::string& A) { custom_marque_pulse = A; }
	const std::string& custom_marque_pulse_get() const { return custom_marque_pulse; }
	void custom_marquee_pulse_set(const std::string& A) { custom_marquee_pulse = A; }
	const std::string& custom_marquee_pulse_get() const { return custom_marquee_pulse; }
	void custom_icon_pulse_set(const std::string& A) { custom_icon_pulse = A; }
	const std::string& custom_icon_pulse_get() const { return custom_icon_pulse; }
	void custom_snap_pulse_set(const std::string& A) { custom_snap_pulse = A; }
	const std::string& custom_snap_pulse_get() const { return custom_snap_pulse; }
	void custom_flyer_pulse_set(const std::string& A) { custom_flyer_pulse = A; }
	const std::string& custom_flyer_pulse_get() const { return custom_flyer_pulse; }
	void custom_cabinet_pulse_set(const std::string& A) { custom_cabinet_pulse = A; }
	const std::string& custom_cabinet_pulse_get() const { return custom_cabinet_pulse; }
	void custom_title_pulse_set(const std::string& A) { custom_title_pulse = A; }
	const std::string& custom_title_pulse_get() const { return custom_title_pulse; }

	// NOVO: amplitude do pulso. 1 = comportamento atual; 2 = dobro; 3 = triplo...
	// Atua sobre marque_pulse e icon_pulse.
	void custom_size_pulse_set(const std::string& A) { custom_size_pulse = A; }
	const std::string& custom_size_pulse_get() const { return custom_size_pulse; }

	// NOVO: list_cintilar = true | false (padrao: false).
	// Com "true", uma borda cintila ao redor do nome do jogo selecionado na
	// lista de texto do tema (mesmo efeito do cursor das imagens).
	void custom_list_cintilar_set(const std::string& A) { custom_list_cintilar = A; }
	const std::string& custom_list_cintilar_get() const { return custom_list_cintilar; }

	// NOVO: list_cintilar_color = "none" | "RRGGBB" | "cor1 cor2" | "R G B"
	// Permite definir uma cor personalizada para o cintilar da funcao list_cintilar.
	void custom_list_cintilar_color_set(const std::string& A) { custom_list_cintilar_color = A; }
	const std::string& custom_list_cintilar_color_get() const { return custom_list_cintilar_color; }
	void list_cintilar_color(const std::string& A) { custom_list_cintilar_color = A; }

	void custom_win_titles_set(const std::string& A) { custom_win_titles = A; }
	const std::string& custom_win_titles_get() const { return custom_win_titles; }
	void custom_win_color_set(const std::string& A) { custom_win_color = A; }
	const std::string& custom_win_color_get() const { return custom_win_color; }
	void custom_bar_info_1_set(const std::string& A) { custom_bar_info_1 = A; }
	const std::string& custom_bar_info_1_get() const { return custom_bar_info_1; }
	void custom_bar_info_1_text_set(const std::string& A) { custom_bar_info_1_text = A; }
	const std::string& custom_bar_info_1_text_get() const { return custom_bar_info_1_text; }
	void custom_bar_info_1_color_set(const std::string& A) { custom_bar_info_1_color = A; }
	const std::string& custom_bar_info_1_color_get() const { return custom_bar_info_1_color; }
	void custom_bar_info_1_font_set(const std::string& A);// { custom_bar_info_1_font = A; }
	const std::string& custom_bar_info_1_font_get() const { return custom_bar_info_1_font; }
	void custom_bar_info_1_align_set(const std::string& A) { custom_bar_info_1_align = A; }
	const std::string& custom_bar_info_1_align_get() const { return custom_bar_info_1_align; }
	void custom_bar_info_2_set(const std::string& A) { custom_bar_info_2 = A; }
	const std::string& custom_bar_info_2_get() const { return custom_bar_info_2; }
	void custom_bar_info_2_text_set(const std::string& A) { custom_bar_info_2_text = A; }
	const std::string& custom_bar_info_2_text_get() const { return custom_bar_info_2_text; }
	void custom_bar_info_2_color_set(const std::string& A) { custom_bar_info_2_color = A; }
	const std::string& custom_bar_info_2_color_get() const { return custom_bar_info_2_color; }
	void custom_bar_info_2_font_set(const std::string& A);// { custom_bar_info_2_font = A; }
	const std::string& custom_bar_info_2_font_get() const { return custom_bar_info_2_font; }
	void custom_bar_info_2_align_set(const std::string& A) { custom_bar_info_2_align = A; }
	const std::string& custom_bar_info_2_align_get() const { return custom_bar_info_2_align; }
	void custom_bar_info_3_set(const std::string& A) { custom_bar_info_3 = A; }
	const std::string& custom_bar_info_3_get() const { return custom_bar_info_3; }
	void custom_bar_info_3_text_set(const std::string& A) { custom_bar_info_3_text = A; }
	const std::string& custom_bar_info_3_text_get() const { return custom_bar_info_3_text; }
	void custom_bar_info_3_color_set(const std::string& A) { custom_bar_info_3_color = A; }
	const std::string& custom_bar_info_3_color_get() const { return custom_bar_info_3_color; }
	void custom_bar_info_3_font_set(const std::string& A);// { custom_bar_info_3_font = A; }
	const std::string& custom_bar_info_3_font_get() const { return custom_bar_info_3_font; }
	void custom_bar_info_3_align_set(const std::string& A) { custom_bar_info_3_align = A; }
	const std::string& custom_bar_info_3_align_get() const { return custom_bar_info_3_align; }
	void custom_bar_info_4_set(const std::string& A) { custom_bar_info_4 = A; }
	const std::string& custom_bar_info_4_get() const { return custom_bar_info_4; }
	void custom_bar_info_4_text_set(const std::string& A) { custom_bar_info_4_text = A; }
	const std::string& custom_bar_info_4_text_get() const { return custom_bar_info_4_text; }
	void custom_bar_info_4_color_set(const std::string& A) { custom_bar_info_4_color = A; }
	const std::string& custom_bar_info_4_color_get() const { return custom_bar_info_4_color; }
	void custom_bar_info_4_font_set(const std::string& A);// { custom_bar_info_4_font = A; }
	const std::string& custom_bar_info_4_font_get() const { return custom_bar_info_4_font; }
	void custom_bar_info_4_align_set(const std::string& A) { custom_bar_info_4_align = A; }
	const std::string& custom_bar_info_4_align_get() const { return custom_bar_info_4_align; }
	void custom_bar_info_5_set(const std::string& A) { custom_bar_info_5 = A; }
	const std::string& custom_bar_info_5_get() const { return custom_bar_info_5; }
	void custom_bar_info_5_text_set(const std::string& A) { custom_bar_info_5_text = A; }
	const std::string& custom_bar_info_5_text_get() const { return custom_bar_info_5_text; }
	void custom_bar_info_5_color_set(const std::string& A) { custom_bar_info_5_color = A; }
	const std::string& custom_bar_info_5_color_get() const { return custom_bar_info_5_color; }
	void custom_bar_info_5_font_set(const std::string& A);// { custom_bar_info_5_font = A; }
	const std::string& custom_bar_info_5_font_get() const { return custom_bar_info_5_font; }
	void custom_bar_info_5_align_set(const std::string& A) { custom_bar_info_5_align = A; }
	const std::string& custom_bar_info_5_align_get() const { return custom_bar_info_5_align; }
	void custom_bar_info_6_set(const std::string& A) { custom_bar_info_6 = A; }
	const std::string& custom_bar_info_6_get() const { return custom_bar_info_6; }
	void custom_bar_info_6_text_set(const std::string& A) { custom_bar_info_6_text = A; }
	const std::string& custom_bar_info_6_text_get() const { return custom_bar_info_6_text; }
	void custom_bar_info_6_color_set(const std::string& A) { custom_bar_info_6_color = A; }
	const std::string& custom_bar_info_6_color_get() const { return custom_bar_info_6_color; }
	void custom_bar_info_6_font_set(const std::string& A);// { custom_bar_info_6_font = A; }
	const std::string& custom_bar_info_6_font_get() const { return custom_bar_info_6_font; }
	void custom_bar_info_6_align_set(const std::string& A) { custom_bar_info_6_align = A; }
	const std::string& custom_bar_info_6_align_get() const { return custom_bar_info_6_align; }
	void custom_bar_info_7_set(const std::string& A) { custom_bar_info_7 = A; }
	const std::string& custom_bar_info_7_get() const { return custom_bar_info_7; }
	void custom_bar_info_7_text_set(const std::string& A) { custom_bar_info_7_text = A; }
	const std::string& custom_bar_info_7_text_get() const { return custom_bar_info_7_text; }
	void custom_bar_info_7_color_set(const std::string& A) { custom_bar_info_7_color = A; }
	const std::string& custom_bar_info_7_color_get() const { return custom_bar_info_7_color; }
	void custom_bar_info_7_font_set(const std::string& A);// { custom_bar_info_7_font = A; }
	const std::string& custom_bar_info_7_font_get() const { return custom_bar_info_7_font; }
	void custom_bar_info_7_align_set(const std::string& A) { custom_bar_info_7_align = A; }
	const std::string& custom_bar_info_7_align_get() const { return custom_bar_info_7_align; }
	void custom_bar_info_8_set(const std::string& A) { custom_bar_info_8 = A; }
	const std::string& custom_bar_info_8_get() const { return custom_bar_info_8; }
	void custom_bar_info_8_text_set(const std::string& A) { custom_bar_info_8_text = A; }
	const std::string& custom_bar_info_8_text_get() const { return custom_bar_info_8_text; }
	void custom_bar_info_8_color_set(const std::string& A) { custom_bar_info_8_color = A; }
	const std::string& custom_bar_info_8_color_get() const { return custom_bar_info_8_color; }
	void custom_bar_info_8_font_set(const std::string& A);// { custom_bar_info_8_font = A; }
	const std::string& custom_bar_info_8_font_get() const { return custom_bar_info_8_font; }
	void custom_bar_info_8_align_set(const std::string& A) { custom_bar_info_8_align = A; }
	const std::string& custom_bar_info_8_align_get() const { return custom_bar_info_8_align; }
	void custom_bar_info_9_set(const std::string& A) { custom_bar_info_9 = A; }
	const std::string& custom_bar_info_9_get() const { return custom_bar_info_9; }
	void custom_bar_info_9_text_set(const std::string& A) { custom_bar_info_9_text = A; }
	const std::string& custom_bar_info_9_text_get() const { return custom_bar_info_9_text; }
	void custom_bar_info_9_color_set(const std::string& A) { custom_bar_info_9_color = A; }
	const std::string& custom_bar_info_9_color_get() const { return custom_bar_info_9_color; }
	void custom_bar_info_9_font_set(const std::string& A);// { custom_bar_info_9_font = A; }
	const std::string& custom_bar_info_9_font_get() const { return custom_bar_info_9_font; }
	void custom_bar_info_9_align_set(const std::string& A) { custom_bar_info_9_align = A; }
	const std::string& custom_bar_info_9_align_get() const { return custom_bar_info_9_align; }
	void custom_bar_info_10_set(const std::string& A) { custom_bar_info_10 = A; }
	const std::string& custom_bar_info_10_get() const { return custom_bar_info_10; }
	void custom_bar_info_10_text_set(const std::string& A) { custom_bar_info_10_text = A; }
	const std::string& custom_bar_info_10_text_get() const { return custom_bar_info_10_text; }
	void custom_bar_info_10_color_set(const std::string& A) { custom_bar_info_10_color = A; }
	const std::string& custom_bar_info_10_color_get() const { return custom_bar_info_10_color; }
	void custom_bar_info_10_font_set(const std::string& A);// { custom_bar_info_10_font = A; }
	const std::string& custom_bar_info_10_font_get() const { return custom_bar_info_10_font; }
	void custom_bar_info_10_align_set(const std::string& A) { custom_bar_info_10_align = A; }
	const std::string& custom_bar_info_10_align_get() const { return custom_bar_info_10_align; }
	void custom_bar_info_10_colorx_set(const std::string& A) { custom_bar_info_10_colorx = A; }
	const std::string& custom_bar_info_10_colorx_get() const { return custom_bar_info_10_colorx; }
	void custom_background_color_set(const std::string& A) { custom_background_color = A; }
	const std::string& custom_background_color_get() const { return custom_background_color; }
	void custom_menu_font_path_set(const std::string& A);// { custom_menu_font_path = A; }
	const std::string& custom_menu_font_path_get() const { return custom_menu_font_path; }
	void custom_menu_font_size_set(const std::string& A) { custom_menu_font_size = A; }
	const std::string& custom_menu_font_size_get() const { return custom_menu_font_size; }
	void custom_menu_title_color_set(const std::string& A) { custom_menu_title_color = A; }
	const std::string& custom_menu_title_color_get() const { return custom_menu_title_color; }
	void custom_menu_font_color_set(const std::string& A) { custom_menu_font_color = A; }
	const std::string& custom_menu_font_color_get() const { return custom_menu_font_color; }
	void custom_menu_font_select_color_set(const std::string& A) { custom_menu_font_select_color = A; }
	const std::string& custom_menu_font_select_color_get() const { return custom_menu_font_select_color; }
	void custom_video_orientation_set(const std::string& A) { custom_video_orientation = A; }
	const std::string& custom_video_orientation_get() const { return custom_video_orientation; }
};

typedef std::list<layout*> playout_container;

#endif
