# AdvMenu Caseiro — AdvMenuPLUS 2026/2027

Frontend arcade baseado no **AdvanceMENU**, evoluído pela **GD Games Technologies**
(Gerdson Dourado, Rio Branco – Acre). É o frontend usado nos arcades caseiros da
GD Games, com rolagem rápida de artes, suporte a vários emuladores e busca de
artes/metadados via ScreenScraper.

> 📖 A documentação completa do projeto está em
> [`DOCUMENTACAO_ADVMENU_PLUS.md`](DOCUMENTACAO_ADVMENU_PLUS.md).

## O que tem neste repositório

| Pasta/arquivo | Conteúdo |
|---|---|
| `advance/` | Código-fonte completo (menu, lib, drivers de vídeo/áudio/input, SDL, Windows, Linux, DOS) |
| `contrib/` | Fontes e extras do menu (fontes bitmap/TTF, hiscore) |
| `EXTRAS/` | Scripts de compilação e DLLs de runtime (SDL, FreeType, Expat, zlib) |
| `support/` | Scripts auxiliares de execução |
| `Makefile`, `configure`, `*.bat` | Sistema de build |
| `DOCUMENTACAO_ADVMENU_PLUS.md` | Documentação oficial detalhada |
| `COPYING` / `COPYING.LIB` | Licença (GPL) |

## Como compilar (Windows)

O projeto é compilado com **MinGW (GCC para Windows)**. O kit completo usado
pelo autor inclui o compilador nas pastas `bin/`, `include/`, `lib/`, `share/`
e `mingw32/` ao lado do fonte; por tamanho (mais de 200 MB e milhares de
arquivos binários), o compilador **não está versionado neste repositório** —
instale o MinGW e deixe o `mingw32-make.exe` no `PATH` (ou copie as pastas do
compilador para a raiz do projeto, como no kit original).

Com o compilador no lugar, na raiz do projeto:

1. `01 - Limpar e Compilar.bat` — limpa e compila tudo;
2. ou `03 - Compilar.bat` — só compila;
3. `02 - Limpar.bat` — só limpa os objetos/executáveis.

Os executáveis gerados são `advmenu.exe` (o frontend), `advcfg.exe`
(configurador de vídeo automático) e `advv.exe` (configurador/testador manual).

## ⚠️ Coloque as SUAS chaves do ScreenScraper

A busca de artes usa a API do [ScreenScraper.fr](https://www.screenscraper.fr/).
**As chaves do autor foram removidas deste código.** Antes de compilar, abra
`advance/menu/scraper.cc` (linhas ~87–88) e troque os placeholders pelas suas
credenciais de desenvolvedor do ScreenScraper:

```cpp
static const char* SCRAPER_DEFAULT_DEV_ID   = "DIGITE AQUI SUA DEV KEY";
static const char* SCRAPER_DEFAULT_DEV_PASS = "DIGITE AQUI SUA API KEY";
```

Alternativa sem recompilar: defina as variáveis de ambiente `SCRAPER_DEV_ID` e
`SCRAPER_DEV_PASS`, que têm prioridade sobre os valores do código.

O login pessoal do ScreenScraper (usuário/senha) é configurado dentro do
próprio AdvMenu e fica gravado no seu `advmenu.rc` local — nunca versione esse
arquivo com as suas credenciais.

## Faça seu fork

Este repositório é público justamente para você poder fazer **fork**, estudar,
modificar e compilar a sua versão. Se melhorar algo, abra um Pull Request ou
conte para a GD Games — crédito ao projeto original é sempre bem-vindo.

## Licença

GPL — veja [`COPYING`](COPYING) e [`COPYING.LIB`](COPYING.LIB). O AdvanceMENU
original é do projeto AdvanceMAME (Andrea Mazzoleni e contribuidores).

## Autor

**GD Games Technologies** — canal no YouTube
[@gdgamestechnologies](https://www.youtube.com/@gdgamestechnologies) ·
blog [GD Games Arcade](https://gdgamerac.blogspot.com/search/label/ADVMENU) ·
site [gdgames.com.br](https://gdgames.com.br)
