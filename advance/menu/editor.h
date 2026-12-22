#ifndef ADV_EDITOR_H
#define ADV_EDITOR_H

#include <string>
#include <vector>

/**
 * Abre o editor gráfico (Win32) da ordem e propriedades dos emuladores (SYSTEMS.xml).
 * @param xml_dir_path Diretório configurado no advmenu.rc para xml_dir.
 * @param emu_list_from_rc Lista de nomes de emuladores lidos das diretivas emulator no advmenu.rc.
 * @return true se o arquivo XML foi salvo / modificado com sucesso.
 */
bool run_systems_editor(const std::string& xml_dir_path, const std::vector<std::string>& emu_list_from_rc);

#endif
