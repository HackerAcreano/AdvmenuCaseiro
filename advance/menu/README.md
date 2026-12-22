# AdvMenuPLUS - Módulo de Interface e Menu (`advance/menu`)

Este diretório contém a implementação em **C++** do subsistema de interface, gerenciamento de menus, temas gráficos, processamento de emuladores e integração de utilitários nativos do **AdvMenuPLUS 2026 / 2027**.

---

## 📁 Estrutura dos Principais Módulos

* **`menu.cc` / `menu.h`**:
  * Laço principal da interface gráfica (*main event loop*).
  * Renderização de barras de informações dinâmicas (`draw_bar_info`), substituição de tags inteligentes (`info_get`, `tag_info_get`).
  * Processamento do estado de navegação e filtros.

* **`submenu.cc` / `submenu.h`**:
  * Ponto central do **Menu do Sistema** (`run_command`), acionado por `Espaço` ou `TAB`.
  * Troca a quente de Temas (`run_selectheme`), Backgrounds (`run_selecbackground`) e Marquees (`run_selecmarquee`) dentro das pastas configuradas (`system_theme_folder`, `system_backgrounds_folder`, `system_marquees_folder`).
  * Módulo de gerenciamento e visibilidade de sistemas (`run_remove_emuladores`).
  * Alternância dinâmica de Tela Cheia / Janela e Bloqueio de Desktop do Windows.

* **`common.cc` / `common.h`**:
  * Normalização universal de strings e decodificação Unicode/ordinais (`normalize_menu_string`, convertendo `\u00b0`, `\u00ba`, `\u00aa`, `-u00b0` para `º` e `ª`).
  * Sanitização flexível de diretórios e caminhos relativos/absolutos (`clean_folder_path`).
  * Conversão segura de texto e caixas (`emu_tolower`), identificação de arquivos de vídeo (`is_video_ext`) e manipulação de paths.

* **`mconfig.cc` / `mconfig.h`**:
  * Registro e carregamento de diretivas do arquivo central `advmenu.rc`.
  * Gerenciamento das pastas de sistema (`system_theme_folder`, `system_backgrounds_folder`, `system_marquees_folder`) e seleções ativas.
  * Resolução de nomes amigáveis de exibição (`name_exibition_lookup`, `emulator_name_exibition_get`, `theme_name_exibition_get`, etc.).
  * Validação sintática segura de configurações de emuladores e flags de visibilidade.

* **`layout.cc` / `layout.h`**:
  * Motor de interpretação e aplicação dos temas `.amp`.
  * Gerenciamento de coordenadas de janelas (`win_snaps`, `win_marquees`, `win_icons`, etc.) e carrosséis múltiplos.
  * Efeitos dinâmicos: pulso de zoom (`marque_pulse`), spinner elástico (`spinner`) e borda cintilante (`list_cintilar`).

* **`emulator.cc` / `emulator.h`**:
  * Identificação, varredura de diretórios e carregamento das coleções de ROMs.
  * Filtragem otimizada de arquivos de BIOS (`bios_`, `_bios`, `-bios`, ` bios`, ` (bios)`, ` [bios]`).
  * Processamento seguro de caracteres estendidos (`unsigned char`) em conversões e buscas.
  * Execução dos emuladores e captura de eventos de término.

* **`scraper.cc` / `scraper.h`**:
  * Integração nativa com a API ScreenScraper.fr para download automatizado de capas, vídeos, marquees e logos.
  * Gerenciamento de credenciais via interface modal nativa Win32.
  * Decodificação de caracteres Unicode (`\u00b0`, `\u00ba` -> `º`), higienização de títulos e sincronização das listas `.lst`.

* **`editor.cc` / `editor.h`**:
  * Editor visual em C++ nativo Win32 para reorganização da ordem dos sistemas em `SYSTEMS.xml`.

* **`color.cc` / `color.h`**:
  * Definição de paletas, esquemas de cores e transparências alfa.

---

## 🛠️ Compilação

Para compilar o AdvMenuPLUS e seus utilitários utilizando o toolchain MinGW integrado, utilize os scripts na raiz do projeto:

* `01 - Limpar e Compilar.bat`: Limpeza completa e compilação do executável.
* `02 - Limpar.bat`: Remoção dos objetos intermediários (`.o`).
* `03 - Compilar.bat`: Compilação incremental rápida.

---

## 🔧 Correções Recentes (16 de Dezembro de 2026)

### `emulator.cc`
* **`quotes_remove` sem ponteiro pendente**: passou a retornar `std::string` por valor (antes retornava `c_str()` de string local) e valida tamanho mínimo antes de remover aspas.
* **`run_process` com verificação de `CreateProcess`**: em caso de falha registra `GetLastError`, restaura o diretório original, libera `linhas_de_comando` e retorna `false`, evitando uso de `PROCESS_INFORMATION` não inicializado.
* **`advmess::compile_zip`**: bloco `if (!found)` reposicionado para fora do laço de ROMs, testando todas as ROMs antes de abortar.

### `text.cc`
* **`cell_manager` com mapa dinâmico**: `backdrop_map` deixou de ser array fixo `[CELL_MAX]` e virou `std::vector<cell_t>` dimensionado por `backdrop_mac`, eliminando risco de estouro em layouts maiores.

### `scraper.cc`
* **Credenciais de desenvolvedor embutidas no código**: `devid = "DIGITE AQUI SUA DEV KEY"` e `devpass = "DIGITE AQUI SUA API KEY"` ficam em `scraper.cc` (com override opcional por `SCRAPER_DEV_ID`/`SCRAPER_DEV_PASS`); não são lidas nem gravadas no `advmenu.rc`. Entradas legadas `screenscraper_devid`/`screenscraper_devpassword` são removidas automaticamente no load/save e ao salvar credenciais. Apenas as credenciais do usuário (`screenscraper_user`/`screenscraper_password`) são persistidas no `.rc`.
* **Credenciais de usuário em texto puro no `.rc`**: `screenscraper_user`/`screenscraper_password` são gravadas diretamente como login e senha (sem prefixo `dpapi:`), com aspas apenas quando contêm espaços. Valores legados `dpapi:<hex>` continuam aceitos na leitura e são regravados em texto puro no próximo salvamento.
* **Cancelamento HTTP sincronizado sem `TerminateThread`**: cancelamento cooperativo com verificação da flag antes de abrir a URL, sinalização via `InterlockedExchange` e troca/limpeza do handle `hUrl` via `InterlockedExchangePointer`; falha em `InternetReadFile` invalida a leitura e remove o arquivo parcial.

### Limpeza geral e compatibilidade C++98
* Removidos código morto, variáveis não utilizadas, funções estáticas órfãs e sombreamentos de variáveis em `menu.cc`, `mconfig.cc`, `text.cc`, `submenu.cc`, `emulator.cc`, `color.cc`, `choice.cc`, `game.cc`, `play.cc`, `textview.cc`, `favlist.cc` e `emuxml.cc`.
* Corrigida a validação de `translucency` em `color.cc` (evitava comparação `unsigned < 0` sempre falsa) e inicialização de `STARTUPINFO` com `memset` em `emulator.cc`.

## 🔧 Correções Recentes (13 de Dezembro de 2026)

### `menu.cc`
* **Removido debug output residual**: Eliminada chamada `puts(buffer)` na tag `%relogio%` (linha 394) que imprimia no stdout.
* **Logging para orientação inválida**: Adicionado `log_std` no `orientation_load` para avisar sobre argumentos desconhecidos (linhas 1310-1311).
* **Correção ortográfica**: "marco" → "março" na tag `%data-completa%` (linha 413) + fallback para mês inválido.

### `text.cc`
* **Compatibilidade C++98**: Substituída sintaxe `= delete` (C++11) por declarações `private` sem implementação nas classes `backdrop_data`, `mp4_audio`, `mp4_reader` e `clip_data`. Garante compilação com GCC 3.x/4.x legados.
* **Prevenção de cópia de recursos**: Mantida semântica de non-copyable para evitar double-free em objetos que gerenciam ponteiros/handles.

### `common.cc`
* **Extensões de vídeo case-insensitive**: Função `is_video_ext` agora converte para minúsculas antes de comparar (ex.: `.MP4`, `.Mkv`, `.AVI` agora detectados corretamente), consistente com `is_gdiplus_ext`.
