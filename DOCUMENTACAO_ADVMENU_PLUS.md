# 🎮 Guia Completo & Documentação Oficial: AdvMenuPLUS 2026

**Desenvolvido por GD Games Technologies**  
*Versão do Sistema:* **AdvMenuPLUS 2026 / 2027 (Build 2026.11.22 - v2027.01.01)**  
*Autor:* **Multijogos 2026 By GD Games**  
*Blog Oficial:* [GD Games Arcade](https://gdgamerac.blogspot.com/search/label/ADVMENU)  
*Canal no YouTube:* [@gdgamestechnologies](https://www.youtube.com/@gdgamestechnologies)  

---

## 📌 1. Visão Geral do AdvMenuPLUS

O **AdvMenuPLUS** é uma evolução customizada e de alta performance do clássico frontend **AdvanceMENU**, projetada especificamente para atender às exigências de gabinetes de arcade comerciais, bartops, consoles retrô e sistemas Multijogos modernos.

Mantendo a lendária estabilidade e baixíssimo consumo de hardware que consagraram o AdvanceMENU, o **AdvMenuPLUS** elimina suas limitações visuais antigas e introduz um ecossistema completo de:
- **Efeitos visuais dinâmicos em tempo real** (carrossel animado, pulso rítmico, spinner com recuo elástico e bordas cintilantes).
- **Renderização com transparência Alpha real (32-bit PNG)** sem cortes pretos ou furos visuais entre camadas.
- **Suporte multimídia moderno** (vídeos MP4 sem engasgos de navegação, snaps PNG/PCX e áudio estéreo MP3/WAV).
- **Gerenciamento dinâmico no menu do sistema** (troca a quente de Temas, Backgrounds, Marquees e Resolução sem fechar o frontend).
- **Novo motor de temas `.amp`** com até 10 barras de informações dinâmicas com suporte a relógio, calendário por extenso, contador de partidas, estatísticas de ROM e tags inteligentes.

---

## 🚀 2. Inovações & Recursos Exclusivos GD Games

### 🎠 2.1. Carrosséis Deslizantes e Artes Individuais Simultâneas
Diferente das versões padrão que exibiam apenas janelas estáticas, o AdvMenuPLUS introduz suporte a carrosséis múltiplos e ao uso simultâneo de carrosséis e artes individuais no mesmo tema:
* **Uso Conjunto (Carrosséis + Artes Individuais)**: Agora você pode usar janelas individuais (`win_snaps`, `win_marquees`, `win_icons`, `win_flyers`, `win_cabinets`, `win_titles`) junto com qualquer um dos carrosséis no mesmo tema `.amp`. Por exemplo, exibir a marquee fixa do jogo atual no topo da tela (`win_marquees`) e uma fileira de marquees navegáveis (`marquee_carousel`) na parte inferior, ou manter o snap/vídeo em destaque enquanto rola capas em `flyer_carousel`.
* **Suporte a Todas as Artes em Carrossel**:
  - **`marquee_carousel`**: Fileira contínua com as marquees dos jogos.
  - **`icon_carousel`**: Fileira contínua com os ícones/logos dos jogos.
  - **`snap_carousel`**: Fileira contínua com snapshots/telas dos jogos.
  - **`flyer_carousel`**: Fileira contínua com capas/panfletos dos jogos.
  - **`cabinet_carousel`**: Fileira contínua com fotos dos gabinetes dos jogos.
  - **`title_carousel`**: Fileira contínua com telas de título dos jogos.
* **Otimização de Alta Velocidade (`backdrop_take`)**: As imagens vizinhas no carrossel são reaproveitadas diretamente da memória RAM durante a rolagem, permitindo navegar a dezenas de jogos por segundo sem queda de quadros ou congelamentos.
* **Carregamento Prioritário na Rolagem Rápida**: As células de carrossel possuem flag prioritária no motor gráfico, mantendo-se sempre visíveis mesmo quando o jogador segura a alavanca para rolar a lista em alta velocidade.

### 💓 2.2. Efeito Pulso / Zoom Rítmico (`marque_pulse` & `icon_pulse`)
* Adiciona uma animação contínua e suave de respiração/pulsação na imagem em foco (marquee ou ícone selecionado).
* **Multiplicador de Amplitude (`size_pulse`)**: Permite ajustar no tema a intensidade do efeito (`1` = discreto/padrão, `2` = dobro, `3` = triplo, etc.).

### 🛞 2.3. Elemento Animado "Spinner" (`spinner`)
* Permite posicionar uma imagem decorativa (ex.: catraca, disco, logotipo ou seta) que dispara um recuo e retorno elástico imediato sempre que o usuário move o cursor para outro jogo.
* **Sentidos Suportados**: `horizontal` ou `vertical`.
* **Deslocamento Configurável (`spinner_pulse`)**: Ajusta em porcentagem e pixels o recuo mecânico da animação.

### ✨ 2.4. Borda Cintilante na Lista de Jogos (`list_cintilar` e `list_cintilar_color`)
* Ao ativar `list_cintilar = true`, o jogo atualmente selecionado na lista de texto recebe um retângulo cintilante pulsante ao seu redor, destacando imediatamente a escolha do jogador mesmo em telas de baixa resolução ou ambientes escuros.
* **Cor Personalizada (`list_cintilar_color`)**: Permite definir uma cor customizada para a borda cintilante (por exemplo: `"FFD700"`, `"yellow"`, `"255 215 0"`, ou duas cores alternadas como `"FFD700 000000"` ou `"yellow black"`). Quando não definido (ou definido como `"none"`), utiliza automaticamente a cor de seleção do menu (`COLOR_MENU_SELECT`).

### 🖼️ 2.5. Motor Gráfico com Recomposição de Camadas (Alpha Blending)
* O AdvanceMENU tradicional apresentava falhas visuais quando janelas de imagens com canal de transparência se sobrepunham (a janela superior "apagava" ou abria um buraco preto na imagem de fundo).
* O AdvMenuPLUS introduziu o algoritmo `compose_area` e `cell_overlaps_other`: se duas ou mais janelas colidirem em coordenadas, o sistema recompõe a área inteira respeitando rigorosamente a ordem de empilhamento de camadas, restaurando o background original antes de desenhar o PNG translúcido.

### 🎥 2.6. Suporte Otimizado a Vídeos MP4
* Pré-visualizações de vídeo em `.mp4` integradas de forma desacoplada: se o frontend requisitar uma imagem estática (snap), ele busca o arquivo `.png`/`.pcx`; se o tema exigir vídeo, o reprodutor de clipes assume o controle sem travar a decodificação da interface gráfica.

### ⚡ 2.7. Recarregamento de Temas e Artes "A Quente"
* **Sem reiniciar o executável:** A troca de temas `.amp`, pastas de backgrounds ou coleções de marquees através do menu copia os arquivos necessários em segundo plano e recarrega os ponteiros de texturas instantaneamente.

### 🔤 2.8. Suporte a Caracteres Especiais/Ordinais (`º`, `ª`) e Fallback Inteligente de Fontes
* **Normalização Universal de Unicode**: Decodifica sequências de escape Unicode (`\u00b0`, `\u00ba`, `\u00aa`), UTF-8 e resíduos de APIs (`-u00b0`, `-u00ba`) para os caracteres acentuados/ordinais nativos (`º` - `0xBA`, `ª` - `0xAA`). Títulos como *"1080º Avalanche"* ou numerações ordinais em listas de jogos são preservados e renderizados com máxima fidelidade.
* **Sistema de Fallback Dinâmico de Glifos (`font.c`)**: Quando um tema utiliza uma fonte TrueType (`.ttf`) customizada que contém apenas caracteres ASCII básicos e não possui os glifos `º`, `°` ou `ª`, o AdvMenuPLUS renderiza o glifo da fonte integrada do sistema (`FONT_TTF`) escalonado no mesmo tamanho exato da fonte ativa, impedindo caracteres invisíveis ou caixas quadradas vazias (*tofu*) na lista de jogos.
* **Robustez com Caracteres Não-ASCII**: Todas as rotinas de manipulação de texto operam com cast seguro para `(unsigned char)`, prevenindo falhas de memória ou comportamento indefinido com códigos estendidos (> 127).

---

## 📂 3. Estrutura de Pastas Recomendada

Para usufruir de todas as automações e seletores do AdvMenuPLUS, mantenha a seguinte árvore de diretórios:

```text
ADVMENU/
│
├── advmenu.exe                     # Executável principal do AdvMenuPLUS
├── advmenu.rc                      # Arquivo mestre e definitivo de configuração
├── advcfg.exe                      # Utilitário de configuração de vídeo/controles
│
├── Layouts/                        # Pasta de Temas
│   ├── skin.amp                    # Layout padrão global
│   ├── MENU_SYSTEMS.amp            # Layout da tela de escolha de emuladores
│   ├── TEMA_PADRAO/                # Subpasta de tema selecionável
│   │   ├── ARCADE.amp
│   │   ├── CAPCOM.amp
│   │   └── skin.amp
│   └── BARTOP_MODERNO/             # Outro tema customizado
│       └── ...
│
├── Artes/
│   └── MENU/
│       ├── background/             # Fundos gerais (.png)
│       ├── titles/                 # Backgrounds por sistema / Subpastas selecionáveis
│       │   ├── PADRAO/
│       │   ├── NEON/
│       │   └── RETRO/
│       ├── marquees/               # Coleções de marquees / Subpastas selecionáveis
│       │   ├── CLASSICAS/
│       │   └── ILUMINADAS/
│       ├── snap/                   # Snaps/Imagens padrão (.png, .pcx, .mp4)
│       ├── icons/                  # Ícones dos sistemas (.ico, .png)
│       ├── flyers/                 # Panfletos/Capas dos jogos
│       ├── cabinets/               # Fotos dos gabinetes dos jogos
│       └── help/                   # Telas de ajuda
│
└── Emuladores/                     # Seus emuladores e ROMs (MAME, RetroArch, etc.)
```

---

## ⚙️ 4. Guia de Configuração: `advmenu.rc` (Arquivo Único e Definitivo)

O **AdvMenuPLUS 2026** adota uma **arquitetura de configuração unificada**. Toda e qualquer dependência do antigo arquivo `advmenu.ini` foi **100% eliminada do código-fonte**. O arquivo `advmenu.rc` agora concentra todas as configurações operacionais: emuladores, diretórios de artes, comportamento da lista, temas ativos e mapeamento de nomes de exibição.

### 4.1. Configurações de Interface e Personalização (`advmenu.rc`)

As configurações de personalização visual são mantidas de forma limpa e direta no `advmenu.rc`:

```ini
# ==============================================================================
# CONFIGURAÇÕES DO SISTEMA (Migradas definitivamente para o advmenu.rc)
# ==============================================================================
system_theme_folder ".\Layouts"                # Pasta raiz dos temas (se vazio, usa .\Layouts)
system_theme_selected "GAMEBOX_VERMELHO"       # Subpasta ativa no diretório de temas
system_backgrounds_folder ".\Artes\menu\titles" # Pasta raiz dos fundos (se vazio, usa .\Artes\MENU\titles)
system_background_selected "REVISTA"          # Subpasta ativa no diretório de fundos
system_marquees_folder ".\Artes\menu\marquees" # Pasta raiz das marquees (se vazio, usa .\Artes\MENU\marquees)
system_marquee_selected "PRATA"               # Subpasta ativa no diretório de marquees
system_numerar_lista "false"                  # "true" ativa numeração ordinal (01, 02...), "false" desativa

# Mapeamento opcional de nomes amigáveis para exibição no menu de seleção:
# theme_name_exibition "NOME_DA_PASTA" "Nome a Exibir"
theme_name_exibition "GAMEBOX_VERMELHO" "Gamebox Vermelho Arcade"
theme_name_exibition "BARTOP_BELAS" "Bartop Belas 16:9"

# background_name_exibition "NOME_DA_PASTA" "Nome a Exibir"
background_name_exibition "REVISTA" "Revista Retrô Ilustrada"
background_name_exibition "NEON" "Linhas Neon Retrô"

# marquee_name_exibition "NOME_DA_PASTA" "Nome a Exibir"
marquee_name_exibition "PRATA" "Prata Clássico Luminoso"
marquee_name_exibition "CLASSICAS" "Marquees Originais Arcade"
```

#### Funcionamento das Diretivas de Sistema:
* **`system_theme_folder`**: Define a pasta raiz onde os temas `.amp` ficam armazenados e onde as subpastas de temas são pesquisadas. Se omitido ou vazio, o padrão é `.\Layouts`. A função nativa `clean_folder_path` sanitiza automaticamente o caminho informado, aceitando caminhos relativos (com ou sem ponto inicial, ex.: `.\Layouts` ou `\Layouts`), barras normais ou invertidas e aspas. Quando configurada, direciona dinamicamente a busca do arquivo de seleção de sistemas (`<pasta>\MENU_SYSTEMS.amp`) e a pasta de layouts de todos os emuladores.
* **`system_theme_selected`**: Armazena a pasta do tema ativo dentro de `system_theme_folder`. A troca pelo menu lista as subpastas em `system_theme_folder`, copia os arquivos `.amp` da subpasta selecionada para a raiz de `system_theme_folder` e recarrega os layouts dinamicamente **sem reiniciar** o Advmenu.
* **`system_backgrounds_folder`**: Define a pasta raiz dos fundos/backgrounds. Se omitido ou vazio, o padrão é `.\Artes\MENU\titles`. Configura dinamicamente o diretório de títulos do sistema (`user_title_path_set`), suportando formatos relativos e absolutos com sanitização automática por `clean_folder_path`.
* **`system_background_selected`**: Armazena a pasta do conjunto de fundos ativo dentro de `system_backgrounds_folder`. A troca pelo menu lista as subpastas em `system_backgrounds_folder`, copia os arquivos `.png` da subpasta para a raiz de `system_backgrounds_folder` e atualiza a interface a quente **sem reiniciar**.
* **`system_marquees_folder`**: Define a pasta raiz dos letreiros/marquees do sistema. Se omitido ou vazio, o padrão é `.\Artes\MENU\marquees`. Configura dinamicamente o diretório de marquees do sistema (`user_marquee_path_set`).
* **`system_marquee_selected`**: Armazena a pasta do conjunto de letreiros ativo dentro de `system_marquees_folder`. A troca pelo menu lista as subpastas em `system_marquees_folder`, copia os arquivos `.png` da subpasta para a raiz de `system_marquees_folder` e atualiza a interface a quente **sem reiniciar**.
* **`system_numerar_lista`**: Controla a numeração ordinal antes dos títulos dos jogos na lista (`"true"` para exibir, `"false"` para ocultar). É alternada instantaneamente pela opção *NUMERAR LISTA / REMOVER NUMERAÇÃO*.
* **`theme_name_exibition` / `background_name_exibition` / `marquee_name_exibition`**: Diretivas multi-registro (`conf_string_register_multi`) que traduzem os nomes das pastas no menu, no mesmo padrão nativo de `emulator_name_exibition`. Caso não haja tradução definida, o sistema exibe o nome da pasta com sublinhados (`_`) substituídos por espaços.

### 4.2. Configurando Emuladores e Controle de Visibilidade (`advmenu.rc`)

Exemplo de configuração completa para Arcade (MAME/AdvanceMAME):

```ini
emulator "ARCADE" generic "C:\Emuladores\MAME\mame.exe" "%s"
emulator_name_exibition "ARCADE" "FLIPERAMA CLÁSSICO"
emulator_removed "ARCADE" "false"
emulator_roms "ARCADE" "C:\Emuladores\MAME\roms"
emulator_roms_filter "ARCADE" "*.zip;*.7z"
emulator_altss "ARCADE" "C:\Emuladores\MAME\snaps;C:\Emuladores\MAME\videos"
emulator_flyers "ARCADE" "C:\Emuladores\MAME\flyers"
emulator_cabinets "ARCADE" "C:\Emuladores\MAME\cabinets"
emulator_marquees "ARCADE" "C:\Emuladores\MAME\marquees"
emulator_titles "ARCADE" "C:\Emuladores\MAME\titles"
emulator_icons "ARCADE" "C:\Emuladores\MAME\icons"
```

> [!NOTE]
> **Controle de Emuladores Ocultos (`emulator_removed`):**
> - `emulator_removed "ARCADE" "false"`: Emulador ativo e visível na navegação.
> - `emulator_removed "ARCADE" "true"`: Emulador oculto da lista.
> O parser C++ nativo processa os dois parâmetros com segurança e suporta integralmente linhas comentadas iniciadas por `#` em qualquer lugar do arquivo. Ao alternar emuladores pelo menu *REMOVER EMULADORES*, a diretiva correspondente é atualizada automaticamente no `advmenu.rc`.

---

## 🎨 5. Guia Definitivo de Temas Personalizados (`.amp`)

Os arquivos com extensão `.amp` contêm as coordenadas, cores, fontes e comportamentos de cada elemento na tela. O sistema lê o layout do emulador ativo (ex.: `ARCADE.amp`) ou utiliza `skin.amp` como padrão.

### 5.1. Sistema de Coordenadas
Todas as coordenadas de janelas e elementos visuais seguem o formato padronizado:
```text
"X  Y  LARGURA  ALTURA"
```
*(Valores expressos em pixels referentes à resolução configurada em `advmenu.rc`).*

---

### 5.2. Tabela de Comandos de Layout (`.amp`)

#### 🖼️ Imagens de Fundo e Elementos Fixos
| Comando | Formato | Descrição |
| :--- | :--- | :--- |
| `background_image_path` | `"caminho\imagem.png"` | Imagem de fundo estática principal. |
| `background_color` | `R G B` | Cor sólida de fundo caso não haja imagem (ex.: `0 0 0`). |
| `help_image_path` | `"caminho\imagem.png"` | Imagem exibida ao pressionar a tecla de Ajuda (F1). |
| `start_image_path` | `"caminho\imagem.png"` | Imagem opcional de carregamento / tela inicial do sistema. |

#### 🪟 Janelas Individuais de Jogo (Para o jogo selecionado)
| Comando | Formato | Descrição |
| :--- | :--- | :--- |
| `win_snaps` | `"x y dx dy"` | Janela para o snapshot ou vídeo MP4. |
| `win_marquees` | `"x y dx dy"` | Janela exclusiva para a Marquee do jogo. |
| `win_icons` | `"x y dx dy"` | Janela para o Ícone/Logo do jogo. |
| `win_titles` | `"x y dx dy"` | Janela da tela de abertura do jogo (*Title screen*). |
| `win_flyers` | `"x y dx dy"` | Janela do panfleto publicitário/capa do jogo. |
| `win_cabinets` | `"x y dx dy"` | Janela com foto do móvel/gabinete do jogo. |
| `win_color` | `R G B` | Cor de fundo opcional para as janelas de arte. |

#### 🎠 Carrosséis e Efeitos Animados GD Games (Podem ser usados junto com as Janelas Individuais)
| Comando | Valores Aceitos | Descrição |
| :--- | :--- | :--- |
| `marquee_carousel` | `"x1 y1 w1 h1 \| x2 y2 w2 h2 \| ..."` | Define posições das marquees em carrossel. A posição central `(N/2)` exibe o jogo atual. |
| `icon_carousel` | `"x1 y1 w1 h1 \| x2 y2 w2 h2 \| ..."` | Define carrossel para logos/ícones dos jogos. |
| `snap_carousel` | `"x1 y1 w1 h1 \| x2 y2 w2 h2 \| ..."` | Define carrossel para snapshots/telas dos jogos. |
| `flyer_carousel` | `"x1 y1 w1 h1 \| x2 y2 w2 h2 \| ..."` | Define carrossel para panfletos/capas dos jogos. |
| `cabinet_carousel`| `"x1 y1 w1 h1 \| x2 y2 w2 h2 \| ..."` | Define carrossel para fotos de gabinetes. |
| `title_carousel` | `"x1 y1 w1 h1 \| x2 y2 w2 h2 \| ..."` | Define carrossel para telas de título. |
| `marque_pulse` / `marquee_pulse` | `"true"` ou `"none"` | Ativa o pulso/zoom contínuo na marquee selecionada (janela e/ou carrossel). |
| `icon_pulse` | `"true"` ou `"none"` | Ativa o pulso/zoom contínuo no ícone selecionado. |
| `snap_pulse` | `"true"` ou `"none"` | Ativa o pulso/zoom contínuo no snap selecionado. |
| `flyer_pulse` | `"true"` ou `"none"` | Ativa o pulso/zoom contínuo no flyer selecionado. |
| `cabinet_pulse` | `"true"` ou `"none"` | Ativa o pulso/zoom contínuo no cabinet selecionado. |
| `title_pulse` | `"true"` ou `"none"` | Ativa o pulso/zoom contínuo no title selecionado. |
| `size_pulse` | `"1"`, `"2"`, `"3"`... | Amplitude do efeito pulso (`1` = padrão, `2` = dobro). |
| `spinner` | `"caminho\imagem.png"` | Caminho da imagem decorativa que reage à navegação. |
| `spinner_pos_size` | `"x y dx dy"` | Posição e dimensões da imagem do spinner na tela. |
| `spinner_sentido` | `"horizontal"` ou `"vertical"` | Eixo do movimento elástico de recuo do spinner. |
| `spinner_pulse` | `"1.0"`, `"2.0"`... | Multiplicador da distância de recuo do spinner. |
| `list_cintilar` | `"true"` ou `"false"` | Liga/Desliga a moldura cintilante ao redor do jogo selecionado. |
| `list_cintilar_color` | `"RRGGBB"`, `"cor"` ou `"cor1 cor2"` | Define a cor do cintilar da borda da lista (`list_cintilar`). |

#### 📜 Lista de Jogos (Texto)
| Comando | Valores / Formato | Descrição |
| :--- | :--- | :--- |
| `list_pos_size` | `"x y dx dy"` | Coordenadas da caixa da lista de texto de jogos. |
| `list_cols` | Número (ex.: `1`) | Número de colunas de texto. |
| `list_rows` | Número (ex.: `12`) | Quantidade de linhas visíveis na lista. |
| `list_align` | `"left"`, `"center"`, `"right"` | Alinhamento do texto dos nomes dos jogos. |
| `list_diagonal` | Número (ex.: `0`, `5`) | Deslocamento / inclinação diagonal gradual da lista (ideal para temas em perspectiva). |
| `list_selected_pos` | `"x y dx dy"` ou `"none"` | Posição e dimensões customizadas de destaque para o item atualmente selecionado. |
| `color_font` / `list_font_color` | `R G B` | Cor do texto dos jogos não selecionados. |
| `color_font_select` / `list_font_select_color` | `R G B` | Cor do texto do jogo selecionado pelo cursor. |
| `font_path` / `list_font_path` | `"caminho\fonte.ttf"` | Fonte TrueType customizada para a lista. |
| `font_size` / `list_font_size` | Número (ex.: `24`) | Tamanho da fonte da lista. |
| `scroll_pos_size` | `"x y dx dy"` | Coordenadas e dimensões da barra/indicador de rolagem da lista. |
| `scroll_color` | `R G B` | Cor da barra/indicador de rolagem da lista. |

#### 🎛️ Personalização do Menu Pop-up do Sistema no Tema (`.amp`)
| Comando | Valores / Formato | Descrição |
| :--- | :--- | :--- |
| `menu_font_path` | `"caminho\fonte.ttf"` ou `"auto"` | Fonte customizada TrueType para os menus pop-up do sistema (Espaço/TAB). |
| `menu_font_size` | Número (ex.: `20`) | Tamanho da fonte dos menus do sistema. |
| `menu_title_color` | `R G B` | Cor do cabeçalho/título da janela de menu. |
| `menu_font_color` | `R G B` | Cor do texto das opções do menu. |
| `menu_font_select_color` | `R G B` | Cor do texto da opção selecionada no menu. |
| `orientation` | `"horizontal"`, `"vertical"` | Orientação do monitor/layout para temas rotacionados ou verticais. |

---

### 5.3. Barras de Informação Dinâmicas (`bar_info_1` a `bar_info_10`)
O AdvMenuPLUS suporta até 10 barras de informações de texto inteligentes por tela. Cada uma aceita posicionamento, fonte, alinhamento, cor e tags dinâmicas.

```text
bar_info_1           = "x y dx dy"
bar_info_1_text      = "TEXTO FIXO E %TAGS%"
bar_info_1_align     = left | center | right
bar_info_1_font      = "caminho\fonte.ttf" (ou "none")
bar_info_1_color     = R G B
```

#### 🏷️ Tabela Completa de Tags Dinâmicas Suportadas

| Tag | O que exibe na tela | Exemplo de Retorno |
| :--- | :--- | :--- |
| `%relogio%` | Horário atual do sistema (24 horas) | `20:45` |
| `%data-completa%` | Data por extenso no padrão brasileiro | `06 de novembro de 2026` |
| `%data-resumida%` | Data abreviada padrão | `06/11/2026` |
| `%emulator%` | Nome amigável traduzido de `emulator_name_exibition` | `FLIPERAMA CLÁSSICO` |
| `%description%` | Nome oficial e completo do jogo selecionado | `Street Fighter II: The World Warrior` |
| `%rom%` | Nome do arquivo ROM em maiúsculas | `SF2.ZIP` |
| `%size%` | Tamanho do arquivo ROM formatado | `48M` ou `512k` |
| `%year%` | Ano original de lançamento da ROM | `1991` |
| `%manufacturer%`| Empresa desenvolvedora / Fabricante | `Capcom` |
| `%type%` | Gênero ou categoria do jogo | `Luta / Versus` |
| `%selected%` | Índice do jogo selecionado (formatado com 2 dígitos) | `07` |
| `%games%` | Total de jogos disponíveis na lista atual | `150` |
| `%resolution%` | Resolução gráfica nativa do jogo | `384x224` |
| `%proportion%` | Proporção de tela original | `4:3` |
| `%refresh%` | Taxa de atualização original do monitor do jogo | `59.63 Hz` |
| `%time%` | Tempo total jogado acumulado neste jogo | `012:35` (Horas:Minutos) |
| `%sessions%` | Quantidade de vezes que este jogo foi iniciado | `42` |
| `%clone%` | Identifica se a ROM é original ou clone de outra | `Clone of sf2` ou `No Clones` |
| `%clones%` | Quantidade numérica de clones existentes | `3` |
| `%favorites%` | Identificador se o jogo está salvo nos favoritos | `★ FAVORITO` |

---

### 5.4. Exemplo Prático de Tema Completo (`ARCADE.amp`)

```ini
; ==============================================================================
; TEMA ARCADE WIDESCREEN - ADVMENU PLUS 2026 BY GD GAMES
; ==============================================================================

background_image_path = ".\Artes\MENU\background\menu.png"
background_color      = 0 0 0

; Janela de Vídeo / Snap do Jogo
win_snaps             = "520 180 640 480"

; Carrossel de Marquees (3 posições: anterior, atual no centro e próximo)
marquee_carousel      = "100 700 320 100 | 480 680 420 130 | 960 700 320 100"
marque_pulse          = "true"
size_pulse            = "2"

; Efeito Spinner lateral (recuo elástico ao rolar lista)
spinner               = ".\Artes\MENU\icons\wheel_spinner.png"
spinner_pos_size      = "460 380 60 60"
spinner_sentido       = "vertical"
spinner_pulse         = "1.5"

; Lista de Jogos com Borda Cintilante
list_pos_size         = "60 180 400 480"
list_cols             = "1"
list_rows             = "12"
list_align            = "left"
list_cintilar         = "true"
list_cintilar_color   = "FFD700"
color_font            = "180 180 180"
color_font_select     = "255 235 40"
font_size             = "22"

; Barra 1: Relógio no canto superior direito
bar_info_1            = "1100 30 150 40"
bar_info_1_text       = "%relogio%"
bar_info_1_align      = "right"
bar_info_1_color      = "255 255 255"

; Barra 2: Data completa no topo
bar_info_2            = "60 30 400 40"
bar_info_2_text       = "%data-completa%"
bar_info_2_align      = "left"
bar_info_2_color      = "200 200 200"

; Barra 3: Contador de Jogos (Ex: 05 / 80)
bar_info_3            = "60 140 300 30"
bar_info_3_text       = "JOGO: %selected% DE %games%"
bar_info_3_align      = "left"
bar_info_3_color      = "0 255 200"

; Barra 4: Fabricante e Ano abaixo do vídeo
bar_info_4            = "520 670 640 30"
bar_info_4_text       = "%manufacturer% (%year%) - GÊNERO: %type%"
bar_info_4_align      = "center"
bar_info_4_color      = "220 220 220"
```

---

## 🕹️ 6. Controles e Menu do Sistema

### 🎮 Comandos Padrão de Arcade / Teclado
| Função | Teclado | Controle Arcade (Painel Jamma/USB) |
| :--- | :--- | :--- |
| **Navegação** | Setas Cima / Baixo / Esq / Dir | Joystick (Alavanca) |
| **Iniciar Jogo** | `Enter` ou `1` | Botão 1 / Player 1 Start |
| **Menu do Sistema** | `Espaço` ou `TAB` | Botão 2 ou Botão de Serviço |
| **Trocar Visualização (Snap/Title)**| `\`` (Crase) | Botão 3 |
| **Alternar Emulador / Sistema** | `[` e `]` | Botões 4 e 5 |
| **Adicionar aos Favoritos** | `F` | Botão 6 |
| **Sair / Retornar** | `ESC` | Player 1 + Player 2 Start |

---

### 📋 Opções do Menu do Sistema GD Games
Ao acionar o Menu do Sistema (tecla `Espaço` ou `TAB`), as seguintes ferramentas exclusivas ficam disponíveis:

1. **MODO JANELA / FULL SCREEN**: Alterna instantaneamente a renderização gráfica entre janela redimensionável e tela cheia exclusiva sem fechar o frontend.
2. **TROCAR RESOLUÇÃO DE TELA**: Abre um seletor dinâmico com todas as resoluções configuradas em `advmenu.rc`. Ao escolher a nova resolução, ela é salva automaticamente no `advmenu.rc` (`display_size <largura> <altura>`) e o AdvMenuPLUS é reiniciado de forma limpa e automática na nova resolução selecionada.
3. **MUDAR ORDEM DOS EMULADORES**: Abre o editor visual em C++ nativo Win32 para reordenar a ordem de exibição dos sistemas na lista (`SYSTEMS.xml`). A pasta de listas é obtida dinamicamente da diretiva `xml_dir` configurada no `advmenu.rc`. Se o arquivo `systems.xml` não existir, ele é gerado automaticamente a partir dos emuladores cadastrados no rc; se já existir, ele é carregado e atualizado preservando customizações e descrições. Possui suporte a travas de posição ("Fixar"), renumeração automática `(01)...`, botões Subir, Descer, Adicionar, Remover e Salvar XML com backup `.bak`. Ao salvar modificações, o AdvMenu reinicia de forma automática para aplicar a nova ordem imediatamente.
4. **BAIXAR LISTAS DE JOGOS (ARCHIVE.ORG)**: Abre o assistente gráfico nativo Win32 (`archive`) para autenticar no Archive.org, ler tabelas de diretórios de coleções e gerar uma página HTML local em `.\Html\<nome>.html` com links diretos clicáveis.
5. **BLOQUEAR DESKTOP / DESBLOQUEAR DESKTOP**: Ativa ou desativa a diretiva `misc_hidedesktop` no `advmenu.rc` e bloqueia/desbloqueia o desktop do Windows imediatamente em tempo real. Funciona tanto em tela cheia quanto em modo janela sem bugar o cursor nem minimizar o Advmenu. Ao sair do frontend, o desktop do Windows é sempre liberado e restaurado automaticamente, mantendo o estado salvo no arquivo de configuração para a próxima inicialização.
6. **REMOVER EMULADORES**: Gerenciador dinâmico para ativar ou ocultar emuladores individualmente. Cada sistema é listado com indicador de visibilidade (`[X]` para emuladores ocultados). Ao confirmar as alterações, a rotina grava a diretiva `emulator_removed "<EMU>" "true"/"false"` diretamente no `advmenu.rc`, sincroniza a lista de emuladores na memória, exibe um aviso visual com **contagem regressiva de 5 segundos** na tela e reinicia o Advmenu de forma limpa para recarregar as listas completas.
7. **TROCAR TEMA**: Abre o seletor com todas as subpastas contidas em `.\Layouts` que possuem arquivos `.amp`. Ao selecionar, copia os arquivos `.amp` da subpasta para `.\Layouts\` e recarrega os ponteiros visuais em tempo real **sem necessidade de reiniciar**. A escolha é salva na diretiva `system_theme_selected` do `advmenu.rc`.
8. **TROCAR BACKGROUND**: Lista todas as subpastas em `.\Artes\MENU\titles` que contêm imagens PNG. Ao escolher, copia as imagens para a pasta de títulos ativa e atualiza a interface a quente **sem necessidade de reiniciar**. A escolha é salva na diretiva `system_background_selected` do `advmenu.rc`.
9. **TROCAR MARQUEE**: Permite alternar coleções inteiras de letreiros contidas em `.\Artes\MENU\marquees`. Copia os PNGs para a pasta ativa em tempo de execução **sem necessidade de reiniciar**. A escolha é salva na diretiva `system_marquee_selected` do `advmenu.rc`.
10. **SCRAPER**: Ferramenta integrada de download automático de artes e vídeos via ScreenScraper.fr com interface esmaecida (fade/darken), barra de progresso em tempo real, gerenciador modal de credenciais e atualização automática dos previews no menu.
11. **REINICIALIZAÇÃO**: Reinicialização limpa do sistema operacional / computador com confirmação prévia.
12. **VOLUME**: Controle interativo em tempo real do volume de áudio master do computador com barra gráfica.
13. **NUMERAR LISTA / REMOVER NUMERAÇÃO**: Alterna dinamicamente a exibição dos números ordinais (ex.: `01 - `, `02 - `) ao lado dos nomes dos jogos na lista principal. Salva o estado (`"true"` ou `"false"`) na diretiva `system_numerar_lista` do `advmenu.rc`.

---

### 📥 6.1 Módulo SCRAPER (ScreenScraper.fr Integrado)

O **SCRAPER** permite baixar automaticamente capas, wheels/logos, screenshots, vídeos, marquees e flyers para seus jogos diretamente no AdvanceMENU Plus:

#### 1. Submenu Integrado e Gerenciamento de Credenciais
Ao clicar em **SCRAPER** no menu principal, o sistema exibe um submenu com duas opções dinâmicas:
1. **BAIXAR MIDIAS**: Abre diretamente a lista de emuladores instalados para iniciar o processo de scraping e download de mídias.
2. **ADICIONAR CREDENCIAIS** ou **EDITAR CREDENCIAIS**:
   * Exibe **ADICIONAR CREDENCIAIS** se as credenciais ainda não estiverem preenchidas.
   * Exibe **EDITAR CREDENCIAIS** caso `screenscraper_user` e `screenscraper_password` já estejam configurados.

Ao clicar em **ADICIONAR CREDENCIAIS** ou **EDITAR CREDENCIAIS**, uma janela gráfica nativa (modal) se abre sobre a interface:
* **Campo Usuário / Login**: Campo de texto para preenchimento do login do site ScreenScraper.fr.
* **Campo Senha**: Campo com máscara de segurança (`***`).
* **Opção Mostrar Senha**: Permite alternar a visualização da senha digitada em texto claro.
* **Botão Testar Conexão**: Conecta via WinINet diretamente à API do ScreenScraper.fr e valida as credenciais instantaneamente (com avisos de sucesso, erro de senha ou cota atingida).
* **Botão Salvar**: Grava as credenciais exclusivamente no `advmenu.rc` (campos `screenscraper_user` e `screenscraper_password`) e na memória do frontend em execução.
* **Botão Remover**: Remove e limpa imediatamente as credenciais do `advmenu.rc` e da memória, voltando a exibir "ADICIONAR CREDENCIAIS" no menu.
* **Navegação Completa por Teclado**: Suporte a tecla `Tab` para alternar campos, `Enter` para salvar e `Esc` para cancelar/fechar.

#### 2. Mapeamento Automático de Destino (`advmenu.rc`)
As artes são gravadas exatamente nas pastas configuradas para cada emulador:
* `emulator_altss`: Screenshots (1º caminho) e Vídeos MP4 (2º caminho após o `;`)
* `emulator_icons`: Wheels / Logos transparentes dos jogos
* `emulator_marquees`: Letreiros / Marquees dos jogos
* `emulator_flyers`: Folhetos / Encartes promocionais
* `emulator_cabinets`: Gabinetes / Caixas 2D/3D
* `emulator_titles`: Telas de abertura / Title screens

#### 3. Funcionamento Visual
* Ao selecionar um emulador no menu do Scraper, o menu principal escurece com efeito translúcido (fade).
* Uma janela modal central exibe o jogo atual, percentual, barra de progresso gráfica e contadores de artes baixadas, existentes ou não encontradas.
* O usuário pode cancelar a qualquer momento pressionando `ESC`.
* Ao concluir, as artes baixadas são automaticamente recarregadas na memória do AdvanceMENU Plus sem necessidade de reiniciar o executável: os ponteiros de previews (`gar`) do emulador e de sistemas são atualizados diretamente em tempo de execução e o frontend retorna imediatamente ao menu principal com reprodução instantânea dos novos vídeos e imagens.

#### 4. Geração e Higienização das Listas de Tradução (.lst)
Durante o processo de scraping, o sistema extrai o título oficial retornado pela API e o persiste no arquivo de tradução `<emulador>.lst` (salvo na pasta configurada em `xml_dir`, por padrão `.\Listas`):
* **Mapeamento Automático ROM ➔ Título Oficial**: Cada jogo identificado recebe uma entrada no formato `game ( name "rom" description "Título Oficial" )`, permitindo que o AdvanceMENU exiba os nomes reais e formatados dos jogos em vez de nomes de arquivos encurtados.
* **Decodificação de Sequências Unicode e Caracteres Ordinais (`º` / `ª` / `\u00b0` / `-u00b0`)**:
  * A API ScreenScraper retorna caracteres acentuados e símbolos ordinais no formato de escape JSON (ex.: `\u00b0` para grau ou `\u00ba` para ordinal masculino). A rotina `clean_api_text` e a função de normalização unificada `normalize_menu_string` decodificam antecipadamente essas sequências (e eventuais resíduos legados como `-u00b0` ou `-u00ba`) diretamente para o caractere nativo `º` (`0xBA`) e `ª` (`0xAA`).
  * Títulos de jogos contendo ordinal (como *"1080º Avalanche"* ou *"Mega Man 2º"*) são gravados de forma legível e sem quebras nos arquivos `.lst`.
  * As rotinas de sincronização `load_lst_file` e `save_lst_file` mantêm e protegem os caracteres ordinais intactos.
* **Higienização de Caracteres Proibidos (`clean_api_text`)**:
  * Títulos de jogos que contêm barras normais (`/`) ou invertidas (`\`), sequências de escape retornadas por APIs JSON (`\/`, `\\`) e separadores de subtítulos (`" / "`, `" \ "`) são automaticamente convertidos para hífens de leitura (`" - "`), preservando a legibilidade e impedindo quebras no formato.
  * Aspas duplas (`"`) contidas no título retornado são convertidas em aspas simples (`'`), impedindo o fechamento prematuro da string no arquivo `.lst`.
  * Barras porventura existentes no identificador da ROM são convertidas em sublinhados (`_`), evitando conflitos com a sintaxe interna do AdvanceMENU para identificação de jogos (`EMULADOR/ROM`).
* **Parser de Leitura Resiliente (`readinfo.c` & `emulator.cc`)**:
  * O analisador sintático de arquivos `.lst` do AdvanceMENU suporta nativamente a sequência de escape `\/` e sequências hexadecimais `\uXXXX` (convertendo `\u00b0` e `\u00ba` para `º` e `\u00aa` para `ª`).
  * O analisador léxico foi tornado tolerante a caracteres de escape não-padrão (`default` seguro), evitando que sequências inesperadas lancem erro fatal (`info_error`).
  * As funções de conversão e busca de texto (`emu_tolower`, `isspace`, `tolower`) realizam cast explícito para `(unsigned char)`, eliminando *undefined behavior* com caracteres acentuados ou de alta ordem (> 127).

#### 5. Renderização Gráfica e Sistema de Fallback de Glifos em Fontes (`font.c` & `text.cc`)
Fontes TrueType personalizadas (`.ttf`) utilizadas em temas retrô/arcade frequentemente contêm apenas a tabela ASCII padrão (códigos 32 a 126), carecendo do desenho de glifos acentuados ou ordinais (`º` - `0xBA`, `°` - `0xB0`, `ª` - `0xAA`).
* **Fallback Dinâmico Transparente**: Se a fonte TrueType do tema ativo não possuir o caractere `º`, o AdvMenuPLUS:
  1. Tenta automaticamente o glifo alternativo (`0xBA` <-> `0xB0`).
  2. Se ainda assim não existir na fonte customizada, o subsistema FreeType carrega a fonte TrueType padrão integrada (`FONT_TTF`), rasteriza o glifo no tamanho exato configurado no layout (`sizex`, `sizey`) e o desenha perfeitamente na posição da lista.
  3. Para fontes de mapa de bits (bitmap/GRX), associa os códigos ordinais aos caracteres equivalentes da tabela gráfica.
* **Resultado Visual**: O frontend nunca exibe quadrados brancos vazios (*tofu*) ou falhas na renderização dos nomes de jogos, garantindo estética impecável em qualquer tema.

---

### 🕹️ 6.2 Módulo REMOVER EMULADORES (Gerenciamento Dinâmico de Sistemas)

O módulo **REMOVER EMULADORES** (`submenu.cc` via `run_remove_emuladores`) permite ao operador do sistema arcade ou multijogos ativar ou ocultar emuladores instalados diretamente pela interface gráfica, sem necessidade de editar arquivos de texto manualmente:

1. **Interface de Seleção**: Lista todos os emuladores cadastrados no `advmenu.rc`. Os emuladores que estão atualmente ocultados recebem a indicação visual `[X]` antes do nome amigável.
2. **Alternância Instantânea**: Pressionar `Enter` sobre qualquer emulador inverte seu estado entre Ativo e Oculto (`emulator_removed "NOME_DO_EMULADOR" "true"` ou `"false"`).
3. **Persistência Exclusiva no `advmenu.rc`**: Ao salvar as alterações, o frontend atualiza o arquivo `advmenu.rc` diretamente, sem redundâncias e sem uso de arquivos `.ini`.
4. **Contagem Regressiva de 5 Segundos & Reinicialização Automática**:
   * Uma mensagem de aviso central é desenhada na tela:
     ```text
     CONFIGURAÇÃO SALVA COM SUCESSO!
     REINICIANDO EM 5 SEGUNDOS...
     ```
   * O sistema executa uma contagem regressiva de 5 a 1 segundo atualizada dinamicamente a cada segundo na interface gráfica, garantindo que o operador visualize com clareza a conclusão do processo.
   * Em seguida, o frontend fecha seus recursos de vídeo e reinicia o `advmenu.exe` de forma transparente (`os_restart`), recarregando todas as listas de jogos com os sistemas adicionados ou removidos.

---

### 🎨 6.4 Troca a Quente de Temas, Backgrounds e Marquees (Sem Reiniciar)

O AdvMenuPLUS possui um motor de aplicação a quente de alta velocidade, executado com APIs Win32 nativas em C++ (`CopyFileA`/`DeleteFileA`) de forma 100% síncrona (sem subprocessos `cmd.exe` em segundo plano), eliminando completamente o lag e garantindo que todas as imagens estejam gravadas em disco antes da renderização:

1. **TROCAR TEMA (`run_selectheme`)**:
   * Varre a pasta `.\Layouts\` procurando subpastas que contenham arquivos `.amp`.
   * Traduz o nome da pasta na lista caso exista a diretiva `theme_name_exibition` no `advmenu.rc`.
   * Ao confirmar a escolha, copia os arquivos de layout da subpasta para `.\Layouts\` (`run_settema`) em milissegundos via `CopyFileA`, recarrega as definições de tela dos emuladores em execução e grava a chave `system_theme_selected "<PASTA>"` no `advmenu.rc`.
2. **TROCAR BACKGROUND (`run_selecbackground`)**:
   * Varre `.\Artes\MENU\titles\` procurando subpastas com imagens `.png`.
   * Traduz o nome da pasta via `background_name_exibition`.
   * Ao confirmar, sincroniza as imagens da subpasta com o diretório de títulos principal (`art_apply_folder`), limpa arquivos órfãos, recarrega os ponteiros de previews na memória e redesenha a tela instantaneamente. Salva `system_background_selected "<PASTA>"` no `advmenu.rc`.
3. **TROCAR MARQUEE (`run_selecmarquee`)**:
   * Varre `.\Artes\MENU\marquees\` procurando subpastas com imagens `.png`.
   * Traduz o nome da pasta via `marquee_name_exibition`.
   * Ao confirmar, sincroniza as imagens com o diretório principal de marquees via Win32 nativo, atualiza as marquees em memória e redesenha o carrossel e letreiros sem delay. Salva `system_marquee_selected "<PASTA>"` no `advmenu.rc`.

---

### 🛡️ 6.5 Diagnóstico de Erros no `advmenu.rc` (Rastreamento de Linha e Janela Modal)

Em caso de falha de sintaxe ou configuração incorreta no `advmenu.rc` (ou arquivos incluídos/layouts), o AdvMenuPLUS agora garante que o usuário seja avisado com precisão:

1. **Rastreamento de Linha em Tempo Real (`advance/lib/conf.c`)**:
   * O parser contabiliza com exatidão a numeração de linhas do arquivo de configuração (`input->line`).
   * No momento em que uma diretiva inicia (`state_tag`), a linha exata é capturada (`tag_line`).
   * Mensagens de erro de opção desconhecida (`Unknown option`), argumento inválido (`Invalid argument`), argumento fora do intervalo (`Out of range`) ou especificação duplicada (`Duplicate specification`) passam a indicar a linha exata:
     ```text
     Unknown option 'opcao_invalida' at line 5 in file 'advmenu.rc'
     Invalid argument 'xyz' for option 'mode' at line 10 in file 'advmenu.rc'
     Duplicate specification of the option 'mode' at line 90 in file 'advmenu.rc'
     ```
2. **Exibição Garantida de Janela de Erro Win32 (`advance/windows/target.c` & `advance/menu/mm.cc`)**:
   * Em qualquer erro que impeça a inicialização, o caminho de erro (`err_init:`) restaura o desktop do Windows (`os_done()`) e invoca `target_flush()`.
   * A caixa de mensagem é exibida com as flags `MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND`, garantindo foco prioritário na tela acima de qualquer janela ativa, eliminando saídas silenciosas e permitindo correção imediata.

---

## 🛠️ 7. Compilação e Código-Fonte

O projeto acompanha scripts em lote prontos para compilar utilizando o toolchain MinGW integrado:

* **`01 - Limpar e Compilar.bat`**: Executa uma limpeza completa dos binários antigos (`make clean`), exclui os executáveis anteriores e compila o `advmenu.exe`, `advcfg.exe` e `advv.exe` a partir do código-fonte C++.
* **`02 - Limpar.bat`**: Apenas remove arquivos intermediários `.o` da compilação.
* **`03 - Compilar.bat`**: Compila incrementalmente apenas os arquivos modificados para maior rapidez durante testes.

---

## 🌐 8. Créditos e Informações Oficiais

O **AdvMenuPLUS** é desenvolvido e mantido com dedicação para a comunidade arcade e retro gamer:

* **Desenvolvedor:** GD Games Technologies (Gerdson)
* **Blog Oficial com Dicas & Downloads:** [https://gdgamerac.blogspot.com](https://gdgamerac.blogspot.com/search/label/ADVMENU)
* **Canal no YouTube com Demonstrações:** [GD Games Technologies](https://www.youtube.com/@gdgamestechnologies)
* **Base do Código Original:** AdvanceMENU por Andrea Mazzoleni (GPL v2).

---

## 📝 9. Registro de Mudanças & Atualizações Técnicas (Changelog Recente)

### 🛡️ Atualização: Correções de Memória, Processos, Scraper e Endurecimento C++98 (16 de Dezembro de 2026)
* **Ponteiro pendente em `quotes_remove` (`emulator.cc`):**
  * A função retornava `c_str()` de um `std::string` local (use-after-free) em cerca de dez chamadas. Agora retorna `std::string` por valor e valida o tamanho mínimo antes de remover aspas.
* **Falha de `CreateProcess` não tratada (`emulator.cc`, `run_process`):**
  * O retorno de `CreateProcess` era ignorado, podendo usar `PROCESS_INFORMATION` não inicializado e retornar sucesso falso. Agora a falha é registrada com `GetLastError`, o diretório original é restaurado, a linha de comando é liberada e a função retorna `false`.
* **Correção de chaves em `advmess::compile_zip` (`emulator.cc`):**
  * O teste `if (!found)` estava dentro do laço de ROMs, abortando a verificação na primeira tentativa sem sucesso. Foi movido para fora do laço, após testar todas as ROMs.
* **Capacidade dinâmica de células (`text.cc`, `cell_manager`):**
  * O array fixo `backdrop_map[CELL_MAX]` (512) foi substituído por `std::vector<cell_t>` dimensionado por `backdrop_mac`, evitando estouro de buffer em layouts com mais células; os acessos passaram a usar endereçamento indexado.
* **Credenciais do ScreenScraper (`scraper.cc`, `scraper.h`, `mconfig.cc`):**
  * Credenciais de desenvolvedor embutidas exclusivamente no código (`devid = "DIGITE AQUI SUA DEV KEY"`, `devpass = "DIGITE AQUI SUA API KEY"` em `scraper.cc`), com substituição opcional pelas variáveis `SCRAPER_DEV_ID`/`SCRAPER_DEV_PASS`; nunca são lidas nem gravadas no `advmenu.rc` (entradas legadas são removidas automaticamente no load/save e ao salvar credenciais).
  * Apenas as credenciais do usuário (`screenscraper_user`/`screenscraper_password`) são persistidas no `advmenu.rc`.
  * As credenciais do usuário são gravadas em texto puro no formato `screenscraper_user "seu_usuario"` / `screenscraper_password "sua_senha"`, sem prefixo `dpapi:`; valores legados com `dpapi:<hex>` ainda são lidos e convertidos automaticamente para texto puro na próxima gravação.
* **Cancelamento seguro de requisições HTTP sem `TerminateThread` (`scraper.cc`):**
  * O cancelamento passou a ser cooperativo: o worker verifica a flag de cancelamento (`InterlockedExchange`) antes de abrir a URL e a limpeza/troca do handle `hUrl` entre threads usa `InterlockedExchangePointer`, evitando fechamento duplo e o encerramento forçado da thread.
  * Timeouts de conexão/recebimento/envio (10s) e detecção de falha em `InternetReadFile` (marcando leitura inválida e removendo arquivo parcial) tornam a operação previsível.
* **Limpeza de código morto e sombreamentos (`menu.cc`, `mconfig.cc`, `text.cc`, `submenu.cc`, `emulator.cc`, `color.cc`):**
  * Removidas variáveis/funções estáticas não utilizadas, overloads órfãos e inicializadores parciais; corrigido `translucency` sem cast de unsigned em `color.cc`; `STARTUPINFO` inicializado com `memset`.

### 🔧 Atualização: Correções de Estabilidade, Compatibilidade C++98 e Sanitização de Dados (13 de Dezembro de 2026)
* **Remoção de Debug Output em Produção (`menu.cc:394`)**:
  * Eliminada chamada residual `puts(buffer)` na tag `%relogio%` que imprimia no console stdout durante a renderização da interface, garantindo saída limpa em ambientes de produção.
* **Validação de Argumentos de Orientação (`menu.cc:1310-1311`)**:
  * Adicionado log de aviso (`log_std`) para argumentos desconhecidos na diretiva `orientation` (ex.: `mirror_x`, `mirror_y`, `flip_xy`), prevenindo configurações silenciosas ignoradas que poderiam confundir o operador.
* **Correção Ortográfica em Localização Brasileira (`menu.cc:413`)**:
  * Corrigido "marco" para "março" (com cedilha) na tag `%data-completa%`. Adicionado fallback seguro para meses inválidos exibindo "mês inválido de ".
* **Compatibilidade C++98 - Eliminação de Sintaxe `= delete` (`text.cc`)**:
  * Substituída a sintaxe C++11 `= delete` em 4 classes gerenciadoras de recursos (`backdrop_data`, `mp4_audio`, `mp4_reader`, `clip_data`) pela técnica padrão C++98 (declaração `private` sem implementação).
  * Garante compilação bem-sucedida com toolchains MinGW/GCC 3.x/4.x legados sem alterar a semântica de não-copiabilidade e prevenção de double-free.
* **Comparação de Extensões de Vídeo Case-Insensitive (`common.cc:701-708`)**:
  * Função `is_video_ext` agora converte a extensão para minúsculas antes da comparação, alinhando com `is_gdiplus_ext` e garantindo detecção correta de `.MP4`, `.Mkv`, `.AVI`, etc. em Windows.

### 💎 Atualização: Suporte a Caracteres Especiais/Unicode, Fallback de Glifos em Fontes e Pastas Configuráveis (22 de Novembro de 2026)
* **Decodificação e Normalização Unicode Universal (`normalize_menu_string`, `clean_api_text`, `readinfo.c`):**
  * Implementada a decodificação abrangente de sequências de escape Unicode JSON (`\u00b0`, `\u00ba`, `\u00aa`) e resíduos legados (`-u00b0`, `-u00ba`) diretamente para os caracteres ordinais/grau correspondentes (`º` - `0xBA`, `ª` - `0xAA`).
  * Suporte nativo no leitor de listas `.lst` (`readinfo.c`), convertendo sequências `\uXXXX` e aceitando caracteres acentuados sem truncamento ou falha léxica.
  * Preservação rigorosa na leitura e gravação dos arquivos `.lst` gerados pelo Scraper (`load_lst_file` / `save_lst_file`).
* **Motor Inteligente de Fallback de Glifos em Fontes (`font.c`):**
  * Implementado fallback dinâmico para fontes TrueType (`.ttf`): quando uma fonte customizada de tema não possui os glifos `º`, `°` ou `ª`, o motor renderiza o glifo da fonte interna `FONT_TTF` no tamanho e proporção exatos da fonte ativa (`sizex`, `sizey`), eliminando caixas vazias ou caracteres invisíveis.
  * Tratamento para fontes bitmap/GRX associando os códigos `0xBA`/`0xAA` aos caracteres equivalentes da tabela gráfica (`0xA7`/`0xA6`).
* **Segurança e Estabilidade com Caracteres Não-ASCII (`emulator.cc`):**
  * Aplicado cast explícito para `(unsigned char)` em todas as funções de manipulação de texto (`tolower`, `isspace`, `emu_tolower`), eliminando comportamento indefinido (*undefined behavior*) e falhas com caracteres de alta ordem (> 127).
* **Pastas de Sistema 100% Configuráveis no `advmenu.rc` (`mconfig.cc`, `submenu.cc`, `common.cc`):**
  * Adicionadas as diretivas oficiais `system_theme_folder`, `system_backgrounds_folder` e `system_marquees_folder`.
  * Sanitização flexível de caminhos com `clean_folder_path` (suporte a caminhos relativos como `.\Layouts` ou `\Layouts`, aspas e barras redundantes).
  * As rotinas de troca a quente de temas, backgrounds e marquees agora operam exclusivamente dentro das pastas configuradas pelo usuário, respeitando subpastas selecionadas e atualizando os diretórios de títulos e letreiros em memória.
* **Diagnóstico de Erros com Rastreamento de Linha e Diálogo Win32 Prioritário (`conf.c`, `target.c`, `mm.cc`):**
  * Rastreamento preciso da numeração de linhas durante a análise sintática de `advmenu.rc` (`tag_line` e `input->line`).
  * Apresentação garantida de janela de erro Win32 com `MB_TOPMOST` e `target_flush()` em todos os pontos de saída crítica (`err_init`), exibindo o número exato da linha com erro de sintaxe.

### ⚡ Atualização: Otimizações de Alto Desempenho e Refatoração de Memória (20 de Novembro de 2026)
* **Zero-Allocation Lookups (`name_exibition_lookup`, `str_case_equals`)**:
  * Eliminada a sobrecarga de alocações dinâmicas repetitivas em heap causadas pela conversão de strings para maiúsculo (`std::transform`) durante a resolução de nomes de exibição.
  * O novo algoritmo unificado `name_exibition_lookup` executa primeiro uma busca direta O(log N) no mapa e, se necessário, realiza a comparação *case-insensitive* caractere a caractere sem qualquer alocação de memória temporária, acelerando drasticamente o ciclo de desenho e as chamadas da tag `%emulator%`.
* **Aceleração Instantânea nos Menus de Temas, Backgrounds e Marquees (`submenu.cc`)**:
  * As rotinas de ordenação e seleção de pastas foram completamente reformuladas com os comparadores `str_case_less` e `str_case_equals`.
  * A abertura dos seletores de temas (`TROCAR TEMA`), fundos (`TROCAR BACKGROUND`) e letreiros (`TROCAR MARQUEE`) agora é instantânea, sem micro-pausas perceptíveis mesmo em bibliotecas com centenas de subdiretórios.
* **Detecção e Filtragem de BIOS em Alta Performance (`emulator.cc`)**:
  * Substituição das extrações de substrings (`lower.substr(...)`) por comparações posicionais de strings em bloco (`lower.compare(...)`).
  * Em coleções massivas com 20.000 a 50.000 títulos, a varredura e exclusão automática de arquivos de BIOS (`bios_`, `_bios`, `-bios`, ` bios`, ` (bios)`, ` [bios]`) ocorre com custo zero de alocação em heap, reduzindo expressivamente o tempo de carregamento inicial das listas.
* **Tratamento Seguro de Emuladores Ocultos no Parser (`mconfig.cc`)**:
  * Emuladores desativados via `emulator_removed` têm sua sintaxe validada com rigor sem instanciar objetos transitórios em memória, prevenindo qualquer risco de vazamento de recursos (*memory leaks*).
* **Sanitização Automática de Caracteres UTF-8 Residuais**:
  * Tratamento transparente de caracteres especiais corrompidos e códigos de substituição UTF-8 (`0xEF 0xBF 0xBD` e `0x83`) em descrições e títulos de menu, eliminando imperfeições visuais na interface.

### 🚀 Atualização: Unificação Arquitetural & Eliminação do `advmenu.ini` (Novembro 2026)
* **Eliminação Definitiva do `advmenu.ini`**:
  * Todo o sistema de carregamento, salvamento e criação de arquivos `.ini` legados (`advmenu_context`, `[AUTOR]`, `[CONFIGURACAO]`, `[TEMAS_NOMES]`, `[BACKGROUNDS_NOMES]`, `[MARQUEES_NOMES]`) foi completamente removido do código-fonte em C/C++.
  * Todas as opções de personalização foram migradas nativamente para o arquivo mestre [advmenu.rc](file:///E:/ADVMENU/advmenu.rc).
  * Criação das diretivas nativas: `system_theme_selected`, `system_background_selected`, `system_marquee_selected` e `system_numerar_lista`.
  * Criação dos mapeamentos multi-registro de nomes de exibição: `theme_name_exibition`, `background_name_exibition` e `marquee_name_exibition`.
* **Tratamento Robusto de Comentários (`#`) e Caracteres BOM**:
  * O leitor central de configurações (`advance/lib/conf.c`) foi corrigido para reconhecer o caractere `#` e `;` como início legítimo de comentários em qualquer coluna.
  * Adicionado descarte de bytes de BOM residual UTF-8 (`0xEF`, `0xBB`, `0xBF`), evitando falhas de inicialização com arquivos editados em editores modernos (Notepad++, VS Code).
* **Correção no Parser de Múltiplos Argumentos (`emulator_removed`)**:
  * Corrigida a rotina de split que rejeitava diretivas com pares chave/valor entre aspas (como `emulator_removed "ARCADE" "false"`), eliminando os alertas falsos de `"Invalid argument"`.
* **Gerenciador "REMOVER EMULADORES" Aprimorado**:
  * O gerenciador agora sincroniza a visibilidade dos sistemas diretamente no `advmenu.rc`.
  * Implementada contagem regressiva de **5 segundos** com aviso gráfico na tela antes da reinicialização transparente do executável.
* **Troca a Quente de Recursos Visuais**:
  * Temas (`.amp`), Backgrounds de títulos (`.png`) e Marquees (`.png`) agora podem ser trocados em tempo de execução sem interrupção nem necessidade de reiniciar o sistema.
* **Módulos Integrados em Win32 Puro**:
  * **ScreenScraper**: Download automático de mídias com janela modal de credenciais, validação online via WinINet e atualização instantânea de previews.
  * **Editor de Ordem de Sistemas**: Interface nativa para organizar o arquivo `SYSTEMS.xml` com backup automático.
  * **Bloqueio de Desktop**: Controle seguro de visibilidade da barra de tarefas e área de trabalho do Windows (`misc_hidedesktop`).
