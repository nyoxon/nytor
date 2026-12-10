# FIXING

## 2026-12-09 - Benchmark Round 2 (memória: S × N)

- Adicionado `scripts/bench_round2.py`: grade `S ∈ {1, 10, 50} MiB` × `L ∈ {64, 512, 4096, 32768} B`, com `N = S/L`; 5 reps, 60 execuções, todas exit 0.
- Medições: RSS estável e pico (`ru_maxrss`, exato; `VmHWM` amostrado pode perder o pico nos casos de 1 MiB).
- Modelo aditivo `Mem = a + b·S + c·N` identificado: fit dos 12 casos (RSS estável) dá `b = 4,051 B/byte`, `c = 125,4 B/linha`, R² = 0,999800.
- Fit só com buffers na heap (excluindo `L = 32768`): `a = 2.778 KiB`, `b = 4,003 B/byte`, `c = 128,5 B/linha`, R² = 0,999997. Confirma 4 B por byte UTF-32 e 128 B/linha = 112 B (`Line`) + 16 B (chunk glibc).
- Pico: inclinação do tamanho ≈ 8 B/byte (texto + buffer de decodificação `4·S`); termo por linha inalterado.
- Modelo bottom-up prevê 11 de 12 casos dentro de +2,6–3,3 MiB (baseline). Exceção: 50 MiB / 32768 B, +9,2 MiB, explicada por mmap: request de 128 KiB vira 33 páginas (135.168 B). Confirmado com `--mmap-threshold 1048576` (grade completa): RSS cai de 214.220 para 207.864 KiB (−6.356 KiB ≈ 1600 × 4 KiB) e o fit dos 12 casos volta a `b = 4,005 B/byte`, `c = 128,4 B/linha`, R² = 0,999978.
- Cross-check com Round 1: 10 MiB / 32768 B reproduz em 0,02%; 10 MiB / 512 B difere 1,2%, dentro da dispersão entre execuções.
- Testes: `make -j4` (nada a rebuildar) e `python3 scripts/bench_round2.py` (60 execuções, todas exit 0).

## 2026-12-09 - Benchmark Round 1 (memória)

- Adicionado `scripts/bench_memory.py` (harness PTY sem dependências) e `BENCHMARKS.md`.
- Round 1: 10 MiB ASCII com N = 1..20480 linhas + caso extremo de 1 caractere/linha (5.242.880 linhas), 5 reps (3 no extremo).
- Medições: RSS estável (`VmRSS`), pico (`VmHWM`/`ru_maxrss`), startup/shutdown; `ru_maxrss` == `VmHWM` em todas as 48 execuções.
- Resultado principal: caso extremo 740.020 KiB estável (722,7 MiB) e 780.644 KiB de pico; modelo bottom-up 720 MiB + ~2,7 MiB de baseline.
- Custo por linha no extremo: 112 B (`Line`) + 32 B (chunk mínimo glibc) = 144 B/linha; vetor de linhas reserva 896 MiB (336 MiB de padding virtual não residente).
- Casos normais multi-linha: memória dominada pelo texto UTF-32 (~40 MiB), ~42,6–45,8 MiB estável; pico ~40 MiB acima do estável pelo buffer temporário de decodificação.
- Regressão: com o caso de 1 linha o R² é baixo (outlier de retenção do alocador); excluindo-o, os casos normais multi-linha dão ~156,7 B/linha (R² 0,975).
- Testes: `make -j12`, `ulimit -f unlimited; make test` e `python3 scripts/bench_memory.py` (48 execuções, todas exit 0).

## 2026-12-09 - Roadmap maintenance (sem docs/clang/benchmarks)

- Parser de config/tema unificado (`parse_key_value`/`parse_style_value`/`parse_quoted_value`, mesma forma de leitura de seções).
- Tokenização: lifecycle passou para helpers de `EditorFile` (`editor_file_*_tokens`), com reset de `tokenized` ao trocar linguagem/plugin.
- Limpeza pontual de includes não usados em módulos de render/prompt tocados.
- Testes: `make -j4`, `ulimit -f unlimited; make test`, `ulimit -f unlimited; make test-integration`, `ulimit -f unlimited; env -u LD_PRELOAD make test-sanitize`.

## 2026-12-08 - Lua errors / script keybinds

- Corrigidas inconsistências da API Lua (`line_count`, retorno de close/change/set_* , leak de seleção, refresh de nome).
- Adicionada associação de scripts Lua a keybinds via `[scripts]` no config (`nome = "keybind"`), com validação de conflitos.
- Erros Lua agora mostram resumo sanitizado no prompt; erros longos/multilinha abrem buffer interno read-only `*lua-error*` com mensagem completa.
- Testes: `make -j4`, `make test`, `env -u LD_PRELOAD make test-sanitize`, `make test-integration` (Linux; testes precisaram de `ulimit -f unlimited` neste ambiente por SIGXFSZ no teste de arquivo).


Documento de acompanhamento das correções relacionadas à gestão do arquivo atual
(`Editor::actual_file` / `Editor::actual_file_index`).

Status geral: **concluído** (correções aplicadas e validadas; ver registro no final).

---

## Contexto

O `Editor` mantém duas representações do arquivo atual:

- `EditorFile* actual_file` (existia em `include/editor/editor.h`; removido na correção)
- `size_t actual_file_index` (`include/editor/editor.h`)

`actual_file` é um cache do elemento em `Editor::files[actual_file_index]`.
Esse cache não é ressincronizado após mutações do vetor (`vector_push`,
`vector_insert`, `vector_remove_and_destroy`), o que gera ponteiros obsoletos
e índices desatualizados.

O `actual_file_index` deve ser a única fonte de verdade; o ponteiro deve ser
sempre derivado dele.

---

## Problema 1: ponteiro obsoleto após `realloc` (use-after-free write)

### Descrição

`Editor::files` é um `Vector` de `EditorFile` por valor. `vector_realloc`
(`src/util/types/vector.c:48`) usa `realloc`, que pode mover o bloco e liberar
o endereço antigo. `vector_push` (`src/util/types/vector.c:85`) e
`vector_insert` (`src/util/types/vector.c:204`) chamam esse `realloc`.

Ao abrir/criar um arquivo, o código insere no vetor e só depois chama
`editor_change_actual_file`:

- `src/editor/core/action.c:1203` (`vector_insert` em `editor_open_file`)
- `src/editor/core/action.c:1003` / `:1007` (`vector_insert` / `vector_push` em
  `editor_create_new_file`)

Dentro de `editor_change_actual_file`, o ponteiro antigo é desreferenciado
**antes** de ser reatribuído:

```c
editor->actual_file->cursor = editor->cursor;   // action.c:702
editor->actual_file->view   = editor->view;     // action.c:703
...
editor->actual_file = ef;                       // action.c:707
```

Se o `realloc` moveu o bloco, as linhas 702-703 escrevem em memória liberada.

### Reprodução

1. Abrir o editor sem arquivo (buffer inicial, capacidade inicial do vetor = 4).
2. `Ctrl+N` -> `open /tmp/a`, `open /tmp/b`, `open /tmp/c` (atinge `size == capacity == 4`).
3. `Ctrl+N` -> `open /tmp/d` (dispara `realloc`).

Confirmado com build ASan (`make sanitize`):

```text
ERROR: AddressSanitizer: heap-use-after-free
WRITE of size 24
 #0 editor_change_actual_file
 #1 editor_open_file
 #2 editor_handle_cmd
freed by:
 #0 realloc
 #1 vector_realloc
 #2 vector_insert
 #3 editor_open_file
```

### Impactos

- Escrita em memória liberada (corrupção de heap latente).
- Perda do `cursor`/`view` salvos do arquivo anterior.
- Pode não crashar no build normal se o `realloc` estender no lugar ou se o
  bloco liberado continuar mapeado.

### Solução proposta

Remover o campo `EditorFile* actual_file` e expor uma função de alto nível que
deriva o ponteiro do índice a cada uso:

```c
EditorFile* editor_get_actual_file(Editor* editor) {
    assert(editor->files.size > 0);
    assert(editor->actual_file_index < editor->files.size);
    return vector_get(&editor->files, editor->actual_file_index);
}
```

Substituir todos os usos de `editor->actual_file` por
`editor_get_actual_file(editor)`.

### Checklist

- [x] Declarar `editor_get_actual_file` em `include/editor/editor.h`.
- [x] Implementar em `src/editor/editor.c`.
- [x] Remover `actual_file` de `struct Editor` (`include/editor/editor.h`).
- [x] Substituir usos de `editor->actual_file` em `src/` e `include/`.
- [x] Ajustar `editor_change_actual_file` para buscar o arquivo antigo pelo
      índice (`editor_get_actual_file`) e não por ponteiro salvo.
- [x] Atualizar testes que atribuem `editor.actual_file` diretamente
      (`tests/test_autocomplete.c`, `tests/test_editor_interaction.c`).
- [x] Rodar `make` e `make sanitize`; repetir a sequência de reprodução.

---

## Problema 2: índice não ajustado ao fechar arquivo não-atual

### Descrição

Em `editor_close_file_impl` (`src/editor/core/action.c`), o índice só é
corrigido dentro de `if (closing_actual)`:

```c
int closing_actual = index == editor->actual_file_index;

if (closing_actual && editor->files.size > 1) {
    int ret = editor_change_prev_file(editor, result, show_error);
    if (ret < 0) return ret;
}

editor_file_del_watcher(ef, editor->file_watch_fd);
vector_remove_and_destroy(&editor->files, index);   // action.c:1327

if (closing_actual) {
    if (editor->files.size > 0) {
        if (index < editor->actual_file_index) {
            editor->actual_file_index--;
        }
    }
    else {
        // cria novo arquivo
    }
}
```

Se `index < actual_file_index` e o arquivo fechado **não** é o atual,
`actual_file_index` não é decrementado, ficando apontando para o elemento
seguinte (ou fora dos limites, se o atual era o último).

O ramo de protótipo também remove sem ajustar nada:

```c
if (ef->type == EDITOR_FILE_PROTOTYPE) {
    vector_remove_and_destroy(&editor->files, index);   // action.c:1274
    return EIE_OK;
}
```

### Reprodução

Caso A (índice fora dos limites):

1. Abrir sem arquivo.
2. `open A`, depois `open B` -> `files = [untitled(0), A(1), B(2)]`, atual `B`
   (`actual_file_index == 2`).
3. `close A` (índice 1, antes do atual).
4. Resultado: `files.size == 2`, mas `actual_file_index == 2`.
5. `Ctrl+S` cai no guard de `editor_save_file` (`action.c:1515-1523`) e não
   salva; `open C` tenta inserir em índice 3 (`> size`) e falha.

Caso B (troca silenciosa de buffer):

1. `open A`, `open B`, `open C` -> atual `C` (índice 2).
2. Trocar para `B` (índice 1).
3. `close A` (índice 0, antes do atual).
4. `actual_file_index` permanece 1, mas o elemento 1 agora é `C`.
   Operações por ponteiro editam `B` (cópia rasa obsoleta), operações por
   índice salvam/abrem `C`: estado dividido.

Caso C (fechar o atual no índice 0 com mais de um buffer):

- `editor_change_prev_file` faz wrap para o último (`action.c:780-790`);
- remover o índice 0 desloca o último elemento para a esquerda;
- o índice é decrementado, mas o ponteiro antigo continua no endereço antigo
  (resolvido pelo Problema 1 ao remover o ponteiro).

### Impactos

- Salvar/abrir/fechar podem operar no arquivo errado ou falhar silenciosamente.
- Índice fora dos limites aborta quando alguma `vector_get` é chamada
  (as `assert` estão ativas no build atual).
- Trocar de buffer com `next`/`prev` mascara/reverte o estado porque
  `editor_change_actual_file` recalcula o ponteiro.

### Solução proposta

Ajustar o índice para **qualquer** remoção, não apenas quando o arquivo
fechado é o atual, e ressincronizar após a remoção. Exemplo:

```c
if (index < editor->actual_file_index) {
    editor->actual_file_index--;
}
else if (closing_actual && editor->files.size > 0 &&
         editor->actual_file_index >= editor->files.size) {
    editor->actual_file_index = editor->files.size - 1;
}
```

Aplicar a mesma lógica no ramo de protótipo antes de retornar.

### Checklist

- [x] Corrigir ajuste de índice no caminho normal de `editor_close_file_impl`
      (delegado a `editor_files_remove_at`).
- [x] Corrigir ajuste de índice no caminho de protótipo
      (também delegado a `editor_files_remove_at`).
- [x] Revisar caso de fechar o último arquivo (criação do novo buffer).
- [x] Adicionar/atualizar testes para fechar arquivo antes do atual
      (`test_editor_files` cobre remoção antes/depois do índice atual;
      fechamento real validado com `/tmp/repro_close.py`).
- [x] Rodar `make` e `make sanitize`.

---

## Problema 3: cache local do ponteiro atravessando mutações

### Descrição

Mesmo após introduzir `editor_get_actual_file`, guardar o retorno em uma
variável local e depois mutar `Editor::files` recria o ponteiro obsoleto:

```c
EditorFile* ef = editor_get_actual_file(editor);
vector_push(&editor->files, &x); // pode mover o vetor
ef->file.dirty = 1;              // ef possivelmente inválido
```

### Solução proposta

Regra de uso: chamar `editor_get_actual_file` imediatamente antes de cada uso
que dependa do estado atual, ou capturar o ponteiro apenas em trechos sem
mutação de `files`. Nunca armazenar o ponteiro como estado persistente.

### Checklist

- [x] Auditar usos locais de `EditorFile*` capturados de `editor->files`.
- [x] Garantir que nenhum deles cruze `vector_push` / `vector_insert` /
      `vector_remove*` nos caminhos de abrir/fechar/trocar arquivo.
- [x] Revisar `editor_close_file_impl` (o `ef` obtido antes da remoção não é
      usado depois de `editor_files_remove_at`).

---

## Diretriz: encapsular mutações de `Vector` em wrappers (escopo atual: `Editor`)

### Motivação

Sempre que um nível mais alto usa um `Vector` diretamente, ele precisa lembrar
de atualizar os dados derivados da estrutura do vetor (índices, ponteiros,
caches, flags). Hoje isso é feito manualmente e de forma inconsistente.

A diretriz é: **código de alto nível não chama `vector_push` /
`vector_insert` / `vector_remove*` diretamente**. Em vez disso, chama wrappers
do próprio tipo, e somente os wrappers chamam as funções de `Vector` e mantêm
as invariantes do tipo.

O projeto já tem exemplos parciais dessa ideia, como `file_push`
(`src/file/file.c:204`), mas ainda há mutações diretas de `File::lines` no
próprio `file.c` (por exemplo `file.c:1589`, `:1655`, `:2349`, `:2677`).
Ou seja: a diretriz deve ser aplicada de forma retroativa também.

Neste momento, o escopo fica limitado ao `Editor`. A mesma abordagem deve ser
avaliada depois para os outros tipos de alto nível que usam `Vector`.

### Wrappers propostos para `Editor::files`

- `editor_files_push(Editor*, EditorFile*)`
  - encapsula `vector_push`; não altera `actual_file_index`.

- `editor_files_insert(Editor*, size_t index, EditorFile*)`
  - encapsula `vector_insert`; exige `index <= files.size`;
  - se `index <= actual_file_index`, incrementa `actual_file_index` para que o
    arquivo atual continue sendo o mesmo após o deslocamento.

- `editor_files_remove_at(Editor*, size_t index)`
  - encapsula `vector_remove_and_destroy`;
  - se `index < actual_file_index`, decrementa `actual_file_index`;
  - se remover o atual e o índice ficar fora dos limites, faz clamp para
    `files.size - 1`; se o vetor ficar vazio, zera o índice;
  - o caso de fechar o último arquivo continua sendo responsabilidade de
    `editor_close_file_impl`, que cria um novo buffer depois.

- `editor_files_free(Editor*)`
  - encapsula `vector_free` e zera `actual_file_index`.

Também existe `editor_get_actual_file_const` para contextos `const Editor*`.

Os wrappers devem manter e verificar a invariante:

```c
editor->files.size == 0 || editor->actual_file_index < editor->files.size
```

### Vantagens

- Elimina a possibilidade de esquecer o ajuste de `actual_file_index`.
- Remove a lógica de manutenção de índice duplicada em `action.c`.
- Cria um ponto único para futuras invariantes (ex.: atualizar outros campos
  derivados do vetor).
- Torna auditoria simples: mutações de `Editor::files` só podem aparecer dentro
  dos wrappers.

### Checklist

- [x] Definir os wrappers de `Editor::files` em `editor.c` / `editor.h`.
- [x] Mover para os wrappers a lógica de ajuste de `actual_file_index`.
- [x] Substituir mutações diretas de `editor->files` em `action.c`, `editor.c`
      e nos caminhos de inicialização/erro.
- [x] Simplificar `editor_close_file_impl` para delegar a estrutura ao wrapper
      e manter apenas a política de qual será o próximo arquivo atual.
- [x] Auditar com busca por `vector_push`, `vector_insert`,
      `vector_remove_and_destroy` e `vector_free` aplicados a `editor->files`
      (restam apenas dentro dos wrappers em `editor.c`).
- [x] Documentar as pré-condições de cada wrapper (índice válida, remoção do
      atual, vetor vazio etc.).
- [x] Registrar como trabalho futuro: aplicar a mesma diretriz a `File::lines`,
      `Window::content` e demais tipos que encapsulam `Vector`.

---

## Acompanhamento: renderização UTF-8 / largura de células

Status geral: **em andamento**.

### Contexto

O editor armazena texto como codepoints UTF-32 (`u32string`) e renderiza em
`src/editor/render/render.c`. A conversão coluna-de-tela <-> índice de codepoint
fica em `src/util/types/cursor.c` (`char_screen_width`, `file_to_screen_x`,
`screen_to_file_x`). O scroll horizontal usa colunas de tela (`editor->view.col_offset`).

### Problemas identificados

1. **Clipping esquerdo desalinha colunas**: quando um caractere com largura > 1
   (tab, wide char) cruza `view.col_offset`, o render pula o caractere inteiro
   (`continue`) sem emitir preenchimento para as colunas visíveis já ocupadas
   pelo caractere. O terminal continua na coluna do gutter e o restante da linha
   é desenhado deslocado.
2. **Render e mapeamento de coluna precisam permanecer consistentes**: qualquer
   ajuste de clipping deve usar a mesma noção de largura usada por
   `file_to_screen_x`/`screen_to_file_x`/`editor_cursor_screen_x`.
3. **Caracteres não-printáveis**: são renderizados como 2 dígitos hex com largura
   fixa 2, mas o valor exibido usa apenas o byte baixo (`uint8_t`). Isso é
   suficiente para controles C0/C1, porém deve ser tornado explícito/seguro para
   evitar representação enganosa.
4. **Renderização por codepoint, não por grapheme cluster**: limitação conhecida
   (combining/ZWJ/emoji podem divergir da largura real do terminal). Não será
   resolvida nesta etapa sem uma mudança maior.

### Checklist

- [x] Corrigir clipping esquerdo para tabs/caracteres largos parcialmente visíveis.
- [x] Garantir que scroll/cursor/screen<->file usem a mesma lógica de largura.
- [x] Tornar renderização de não-printáveis explícita e consistente com a largura.
- [x] Adicionar testes/regressões para largura de tab/wide/não-printável e clipping.
- [x] Rodar testes/sanitizers/format-check relevantes.

### Registro

- `src/editor/render/render.c`: renderiza por colunas visíveis (inclui `left_skip`/`right_skip`) e preenche células parciais de tabs/wide/não-printáveis com espaços; não-printáveis só desenham hex quando totalmente visíveis.
- `src/editor/core/prompt.c`: scroll horizontal do prompt passou a usar largura de tela (`char_screen_width`/`file_to_screen_x`) em vez de fatias por índice de codepoint.
- `tests/test_editor_interaction.c`: regressão para tab e caractere wide cruzando a borda esquerda com `col_offset`.

Validação (Linux, neste patch): `make test`, `env -u LD_PRELOAD make test-sanitize`, `make test-integration`, `make format-check`.

---

## Auditoria: uso de `Vector` pelos demais tipos

### Método

Foram procurados todos os campos `Vector` em tipos do projeto, todas as
chamadas de mutação (`vector_push`, `vector_insert`, `vector_remove*`,
`vector_reserve`, `vector_realloc`, `vector_free`) e os pontos que guardam
ponteiros/índices derivados desses vetores. O foco foi o mesmo do
`Editor::actual_file`: um ponteiro obtido de `vector_get`/`vector_get_const`
que continua sendo usado depois de uma operação que pode mover ou destruir os
elementos.

### Tipos que encapsulam `Vector`

| Tipo | Campo | Uso principal | Situação |
| --- | --- | --- | --- |
| `Editor` | `files` | buffers abertos | corrigido com accessor + wrappers |
| `Editor` | `lang_plugins_data` | dados dos plugins carregados | seguro; não há ponteiro persistente para elementos |
| `Config` | `language_plugins` | nomes de plugins (`char*`) | seguro; não há cache de ponteiro para elementos |
| `File` | `lines` | linhas do arquivo | sem cache interno; API retorna ponteiros internos (atenção) |
| `Line` | `tokens` | tokens do lexer | sem cache interno; `line_tokenize` substitui o vetor |
| `u32string` | `text` | code points UTF-32 | sem cache interno; API expõe `uint32_t*` interno (atenção) |
| `Window` | `content` | linhas exibidas em janelas | sem cache interno; usos atuais reconsultam por índice |
| `ReplaceData`/`Operation` | `replacements` | posições de substituições | seguro quanto a ponteiros; atenção à semântica de posse |

Tipos que contêm os acima por valor (`EditorFile`, `Clipboard`, `Prompt`,
`History`, etc.) herdam indiretamente essas regras.

### Resultados por tipo

#### `Editor::files`

Já tratado nas seções anteriores. Era o único caso com ponteiro persistente
explícito (`Editor::actual_file`) e com índice mantido manualmente. Agora todo
acesso passa por `editor_get_actual_file` e toda mutação passa pelos wrappers
`editor_files_*`.

#### `File::lines`

Não há campos que guardem ponteiros ou índices para elementos de `lines` dentro
de `File`. As funções `file_get_line`, `file_get_line_text` e
`file_get_line_tokens` retornam ponteiros emprestados para dentro do vetor, e a
maioria dos chamadores os usa imediatamente, sem mutar `lines` no meio.

Foram encontrados dois pontos que usavam um ponteiro depois de uma remoção,
seguros apenas porque `vector_remove_and_destroy` desloca somente os elementos
posteriores ao removido e não realoca:

- `file_merge_lines`: usava `prev_line->dirty` depois de remover a linha `y`;
- `delete_multiline`: usava `first_line->dirty` depois de remover linhas em
  `start.y + 1`.

Ambos foram ajustados para marcar `dirty` antes da remoção, eliminando a
dependência implícita do comportamento atual de `vector_remove*`.

Ponto de atenção de API: qualquer chamada que insira/remova linhas pode
invalidar um `Line*`/`u32string*` obtido antes. Chamadores não devem guardar
esses ponteiros atravessando `file_insert_newline`, `file_merge_lines`,
`file_delete_selection`, `file_paste_*`, etc.

#### `Line::tokens`

`Line` não guarda ponteiros para os próprios tokens. `line_tokenize` monta um
vetor temporário, libera o antigo e substitui `line->tokens`. Portanto:

- um `Vector*` devolvido por `file_get_line_tokens` fica inválido após a linha
  ser retokenizada;
- ponteiros para elementos (`struct token*`) ficam inválidos após qualquer
  `vector_push`/`vector_free` no vetor de tokens.

Os usos atuais em renderização e navegação leem os tokens imediatamente, sem
retokenizar no meio. Não foi encontrado uso após mutação.

#### `u32string::text`

Não há cache interno de ponteiros. As funções `u32string_into_ptr` e
`u32string_into_ptr_const` expõem diretamente o buffer interno; qualquer
`push`, `insert`, `remove`, `remove_range`, `reserve` ou substituição pode
realocar/libertar esse buffer.

Além da invalidação normal, existe uma pré-condição implícita de aliasing em
`u32string_append_raw`, `u32string_prepend_raw` e
`u32string_insert_range_raw`: o texto de origem não deve apontar para dentro da
própria string de destino. Essas funções chamam `u32string_reserve` antes de ler
a origem; se a origem for interna, ela pode ser invalidada pelo `realloc` (e
`memcpy` com regiões sobrepostas é indefinido). Não foi encontrado nenhum
chamador atual que viole isso, mas a API ainda não documenta essa restrição.

#### `Window::content`

Não há cache de ponteiros para elementos. `Window.cursor`/`Window.view` guardam
apenas posições.

O caso mais delicado é `on_select_open_file` (`cmd.c`): ele obtém
`selected` (ponteiro para um elemento de `content`) e `actual_dir` (cópia
alocada por `u32string_into_u8`), depois libera e reconstrói
`window.content` ao navegar em diretório. O ponteiro `selected` não é usado
depois da liberação; `actual_dir` aponta para memória própria, não para o
vetor. Não foi encontrado uso inválido.

Observação de posse: em alguns pontos o código faz
`editor->window.content = matches/content` depois de `window_new`. Isso
transfere a posse do vetor e descarta o vetor vazio inicial de `window_new`.
Funciona hoje, mas é uma transferência manual que merece wrapper/documentação
se `Window` passar a ter mais invariantes.

#### `Config::language_plugins` e `Editor::lang_plugins_data`

`Config::language_plugins` guarda `char*` alocados individualmente. O vetor
pode realocar, mas ninguém guarda `char**` de elementos entre mutações;
`load_lang_plugins` consome os nomes e libera o vetor no final.

`Editor::lang_plugins_data` guarda `LangPluginData` por valor. O campo
`EditorFile::language` aponta para o `struct language_plugin` estático do `.so`
(obtido de `data->language`), não para o elemento do vetor. Assim, uma
realocação de `lang_plugins_data` não invalida `EditorFile::language`. O que não
se deve fazer é guardar um `LangPluginData*` de `vector_get` atravessando uma
mutação do vetor.

#### `ReplaceData::replacements`

`Operation` contém um `Vector` de `Position` em `replace.replacements`. O vetor
é movido por valor para a pilha de undo/redo; `operation_inverse` compartilha
esse vetor por cópia rasa e a operação original é descartada. O código atual não
destrói as duas cópias, então não há double free, mas a semântica é de
“move-only”: não copie uma `Operation` e depois destrua as duas.

Dentro de `delete_from_replacements`/`replace_from_replacements`, o código
monta um novo vetor e faz `vector_free(replacements); *replacements = new;`.
Não há uso de ponteiro para elemento antigo depois da troca.

#### Vetores locais/temporários

Alguns fluxos também fazem transferência de posse por cópia rasa:

- `get_ordened_words` (`auto_complete.c`): move `u32string` de `words` para
  `strings` e libera `words` com destrutor `NULL`; a posse dos buffers passa
  para `strings`.
- `cmd.c`: vetores de candidatos/matches são atribuídos a
  `editor->window.content`, transferindo a posse.

Não foi encontrado uso de ponteiro para elemento depois da transferência, mas
esses pontos devem seguir a mesma regra: depois de `vector_push`/`vector_free`
em um vetor, não reutilizar ponteiros para seus elementos.

### Conclusão da auditoria

Fora de `Editor::files`, não foi encontrado um novo caso de ponteiro persistente
invalidado por mutação. Após os ajustes, restam estes pontos de atenção:

1. `File::lines`: usos pós-remoção que dependiam do comportamento atual de
   `vector_remove*` foram corrigidos; a API ainda retorna ponteiros emprestados
   que não devem atravessar mutações.
2. `Line::tokens`: ponteiros para tokens/`Vector` ficam inválidos após
   retokenização.
3. `u32string::text`: ponteiros internos ficam inválidos após mutação, e as
   funções `*_raw` têm a proibição de aliasing agora documentada.
4. `Window::content` e vetores locais: transferências de posse manuais.

Próximo passo recomendado: quando esses tipos ganharem invariantes próprias,
criar wrappers análogos aos `editor_files_*` para `File::lines`,
`Window::content` e `Line::tokens`.

### Checklist da auditoria

- [x] Enumerar todos os campos `Vector` dos tipos do projeto.
- [x] Auditar mutações e usos de ponteiros por tipo.
- [x] Registrar riscos latentes e pontos seguros.
- [x] Documentar a invalidação de ponteiros na API de `Vector`.
- [x] Documentar pré-condição de aliasing em `u32string_*_raw`.
- [x] Revisar e ajustar os usos pós-remoção em `File::lines`.
- [ ] Criar wrappers para `File::lines`, `Window::content` e `Line::tokens`
      (trabalho futuro, mesma diretriz do `Editor::files`).

---

## Plano de validação

- [x] `make` (build normal).
- [x] `make sanitize` (ASan + UBSan).
- [x] Reproduzir a Sequência 1 (abrir 5º buffer): `/tmp/repro_fixed.py`
      confirmou ausência de `heap-use-after-free`.
- [x] Reproduzir o Caso de fechar arquivo anterior ao atual:
      `/tmp/repro_close.py` fechou `B` (índice 1) com atual `C` (índice 2),
      digitou marcador e salvou; `C` recebeu o texto e `A`/`B` ficaram intactos.
- [x] Rodar a suíte de testes existente: `make test`,
      `build/test_runner_sanitize` (com `LD_PRELOAD` do libasan neste ambiente)
      e `make test-integration`.
- [x] Verificar manualmente: abrir vários buffers, fechar um anterior ao atual,
      salvar e abrir novos arquivos.
- [x] Confirmar por busca que não restam mutações diretas de `editor->files`
      fora dos wrappers.

---

## Registro de progresso

| Data | Alteração | Status |
| --- | --- | --- |
| 2026-12-03 | Documento criado; problemas mapeados e soluções propostas | planejado |
| 2026-12-03 | Adicionada diretriz de wrappers para mutações de `Vector` (escopo: `Editor`) | planejado |
| 2026-12-03 | Removido `actual_file`; criados accessor e wrappers; usos migrados | concluído |
| 2026-12-03 | `editor_change_actual_file`, `create/open/close` ajustados | concluído |
| 2026-12-03 | Testes migrados; criado `test_editor_files` para invariantes | concluído |
| 2026-12-03 | ASan: UAF original não reproduz; fechamento anterior ao atual OK | validado |
| 2026-12-03 | `make test`, suíte sanitize e `make test-integration` passam | validado |
| 2026-12-03 | Leak de teste antigo em `test_editor_interaction` corrigido | concluído |
| 2026-12-03 | Auditoria de `Vector` em `File`, `Line`, `u32string`, `Window`, plugins, config e histórico | concluído |
| 2026-12-03 | Documentada invalidação de ponteiros na API de `Vector` | concluído |
| 2026-12-03 | `file_merge_lines`/`delete_multiline` ajustados para não usar ponteiro após remoção | concluído |
| 2026-12-03 | Documentada pré-condição de aliasing de `u32string_*_raw` | concluído |
| 2026-12-03 | Pós-ajustes: `make test`, sanitize (ASan/UBSan) e integração passam | validado |
| 2026-12-03 | Revisão do diff: insert em vetor vazio e doc de `vector_get` corrigidos | concluído |
| 2026-12-03 | Revalidação final após revisão: testes, sanitize e integração passam | validado |
| 2026-12-04 | Iniciada revisão de correção e robustez das funções de `src/file/file.c` | em andamento |

---

## Milestone: revisão de `src/file/file.c`

### Objetivo

Revisar as funções de `File` em busca de falhas sutis de correção e robustez,
sem presumir que o comportamento atual esteja correto apenas porque os fluxos
usuais funcionam. O foco inclui limites e posições, aritmética de tamanhos,
falhas de alocação e I/O, atomicidade de operações, invalidação de ponteiros e
consistência de flags/estado após falhas.

### Progresso e achados iniciais

Esta é uma revisão estática inicial; os achados abaixo ainda precisam ser
triados e, quando necessário, reproduzidos antes de propor correções.

#### `file_set_name`: atualização transacional dos caminhos — correção aplicada

Com `destroy != 0`, a função liberava `filename`, `relative` e `absolute` antes
de calcular os novos valores. Havia retornos antecipados durante a construção
do caminho — por exemplo, quando o caminho relativo não cabe em `candidate` —
que deixavam os campos contendo ponteiros pendentes. As alocações com `strdup`
também não eram verificadas e podiam deixar a estrutura parcialmente atualizada.

Correção aplicada: os três campos são preparados em um `FileName` temporário,
com todas as alocações verificadas, e só são transferidos ao `File` quando a
preparação termina. `file_set_name` mantém os valores atuais em caso de falha;
`file_open` propaga os erros. A API também oferece `file_name_prepare` e
`file_set_name_take` para preparar metadados antes de uma operação que não pode
ser desfeita com segurança após uma falha de alocação.

`editor_set_file_name` prepara o novo nome antes de renomear no sistema de
arquivos e transfere os metadados sem alocação após o rename. Em caso de falha
do rename, tenta restaurar o watcher antigo. `editor_create_internal_file`,
`newas` e a saída do comando de shell também preparam o nome antes de associá-lo
ao buffer. A busca foi substituída por `editor_find_file`, cujo retorno separa
falha ao normalizar caminhos de uma busca válida sem correspondência; os
comandos `newas`, `close`, `close!` e `open` tratam os dois casos
separadamente.

`file_name_prepare` agora rejeita caminho vazio e caminho terminado em `/`.
Para destinos existentes, resolve o caminho original com `realpath` antes de
qualquer simplificação, preservando a semântica de symlinks e `..`. Para
destinos novos, resolve o maior prefixo existente na ordem original e anexa os
componentes restantes, normalizando separadores repetidos e `.`. Se um `..`
vier depois de um componente ainda inexistente, retorna `ENOENT`: nesse caso o
caminho original não pode ser resolvido com segurança e seria recusado pelo
sistema de arquivos. Destinos novos sob diretórios existentes continuam
aceitos; `file_open` reporta falhas ao abrir/criar o destino.

A alteração foi revisada estaticamente nesta etapa; build e testes não foram
executados. Ainda é necessário validar o comportamento em plataformas e
filesystems diferentes, especialmente nomes próximos aos limites de tamanho e
falhas de permissão durante a resolução.

#### `file_save`: destino truncado antes de completar a gravação — correção aplicada

O arquivo de destino era aberto com `O_TRUNC` antes de converter e escrever todas
as linhas. Se uma conversão UTF-8, escrita ou fechamento falhasse, a função
preservava `dirty`, mas o conteúdo anterior no disco podia já ter sido perdido
ou substituído parcialmente.

Correção aplicada: para arquivos regulares, `file_save` grava em um temporário
no mesmo diretório (`.nytor-<nome>-XXXXXX`), preserva modo e dono, copia
extended attributes, faz `fsync` e só então renomeia sobre o destino. O
temporário é removido em todos os caminhos de falha, e o arquivo original
permanece intacto se conversão, escrita, `fsync` ou `close` falharem.

- O caminho in-place antigo é mantido como fallback para alvos não regulares
  (dispositivos, FIFOs), falhas de permissão ao criar/renomear o temporário,
  filesystems que rejeitam `fchmod` e caminhos longos demais para o nome do
  temporário.
- `fsync` não suportado pelo filesystem (`EINVAL`/`ENOTSUP`/`EOPNOTSUPP`) é
  ignorado em vez de falhar o save; o `fsync` do diretório é best-effort.
- Extended attributes são copiados best-effort. No Linux isso inclui as POSIX
  ACLs e labels de segurança expostos como xattrs. Falhas de leitura ou escrita
  de atributos nunca fazem o save falhar.
- Hard links são intencionalmente quebrados pelo rename atômico.
- Salvar exige permissão de escrita no diretório pai; sem ela, o fallback
  in-place cobre a operação.

**Validação em FreeBSD 15.1:** o ramo FreeBSD foi construído e executado na
VM. Passaram `gmake test`, `gmake test-sanitize` (ASan/UBSan) e a integração PTY.
Foram adicionados testes específicos:

- cópia de extended attribute no namespace `USER` antes do save e verificação
  do valor depois do rename (executado em `/tmp` sobre ZFS);
- rearme do watcher kqueue: após o rename, o watcher de arquivo é reatado ao
  novo inode e ainda recebe `NOTE_ATTRIB`. O teste foi validado negativamente
  (sem o rearme, ele falha), confirmando que detecta a regressão.

Limitações remanescentes no FreeBSD: POSIX ACLs não são xattrs e não são
copiadas; o namespace `SYSTEM` é copiado best-effort, mas não foi exercitado por
teste porque normalmente exige privilégio. O fallback acionado quando `fchmod`
é rejeitado pelo filesystem (vfat/FUSE) é defensivo e não foi exercitado por
teste, pois não havia um filesystem desse tipo disponível no ambiente. O caminho
de limpeza após falha de `rename` também não tem teste dedicado, por não ser
possível forçar a falha sem privilégios; a limpeza é feita por um único ponto de
saída que sempre fecha o descritor e remove o temporário.

#### Posições e limites nas operações de edição — correção aplicada

`file_insert_newline` calculava `line_size - pos.x` sem validar localmente que
`pos.x <= line_size`; uma posição fora da linha causava underflow e podia levar
a uma alocação/cópia inválida. A correção valida o ponteiro `file`, o índice
`pos.y` e a coluna `pos.x` antes da subtração, retornando `ERROR_NULL_POINTER`
ou `ERROR_INDEX_OUT_OF_BOUNDS`, e verifica os tamanhos de alocação de head e
tail. O contrato está documentado em `include/file/file.h` e é coberto por
`test_file_newline_bounds`, que exercita índice fora do arquivo, coluna além do
fim da linha, ponteiro nulo e a inserção válida no fim da linha. As chamadas em
`editor_insert_newline` e na colagem multiline continuam passando posições
preparadas pelo editor.

Outras funções de edição também obtêm linhas por índice diretamente e dependem
de posições válidas fornecidas pelo chamador. A revisão deve separar
pré-condições garantidas pelo editor de entradas que a API pública precisa
validar.

#### Diagnósticos de análise estática em `file.c`

O Clang reportou possíveis ponteiros nulos em `file_merge_lines`,
`file_indent_a_line`, `file_unindent_a_line`, `delete_within_line`,
`delete_multiline` e `file_copy_selection`, além de use-after-free em
`read_file`. Vários caminhos parecem depender de relações entre tamanhos que
podem tornar o aviso falso positivo; `realloc` que falha também mantém a
alocação original, então o aviso de `read_file` não está confirmado. A triagem
deve verificar essas relações incluindo overflow, cópias de tamanho zero e
aritmética de ponteiros nulos, antes de encerrar cada aviso como falso positivo.

Na continuação da revisão, `file_copy_selection` mostrou uma cópia cujo tamanho
pode ser zero. O código calculava o ponteiro de origem mesmo nesse caso, inclusive
para linhas vazias cujo buffer UTF-32 pode ser nulo. A cópia agora só é feita
quando há code points a copiar, evitando essa aritmética de ponteiro nulo.

#### Aritmética de tamanhos e alocações

Foram adicionadas verificações de soma e de multiplicação por
`sizeof(uint32_t)` em `file_merge_lines`, `file_indent_a_line`,
`delete_multiline` e `file_copy_selection`. Overflow retorna
`ERROR_FILE_TOO_LARGE`; falha de alocação continua retornando `ERROR_MALLOC`.
`file_copy_selection` também valida linhas e colunas da seleção antes de
subtrair posições ou calcular o tamanho do clipboard. Em erro de validação ou
overflow, o texto do clipboard permanece inalterado.

Os campos `Selection::linewise` e `Clipboard::linewise` foram removidos. A
seleção nunca marcava esse modo e a colagem não consultava o metadado; ele não
alterava o comportamento efetivo do editor.

As operações preservam o texto original até a alocação e cópia do buffer
temporário terminarem. O caminho multiline converte overflow separadamente de
falha de alocação ao reportar o erro. As mudanças foram validadas por build,
sanitizers, integração PTY, Valgrind e análise estática em Linux e FreeBSD.

### Checklist

- [x] Inventariar funções e operações de alocação, cópia, I/O e mutação de
      `File::lines`.
- [x] Fazer uma primeira triagem dos diagnósticos do Clang/GCC referentes a
      `file.c`.
- [x] Tornar `file_set_name` transacional e propagar seu erro em `file_open`.
- [x] Preparar nomes antes de renames e transferi-los sem alocação após o
      sucesso da operação no sistema de arquivos.
- [x] Migrar os chamadores de alto nível e separar erro de normalização de
      “arquivo não encontrado” em `editor_find_file`.
- [x] Definir o contrato para caminho vazio, normalização lexical, symlinks e
      destinos ainda inexistentes.
- [x] Revisar inicialização e ciclo de vida de `File`.
- [x] Revisar leitura, sincronização e gravação, incluindo efeitos de falhas
      parciais de I/O e conversão.
- [x] Definir e implementar a estratégia de gravação segura de `file_save`
      (temporário + `fsync` + rename, com fallback in-place).
- [x] Validar em FreeBSD o rename atômico com rearme do watcher kqueue e a
      cópia de extended attributes; POSIX ACLs permanecem não copiadas.
- [x] Revisar operações de linha, indentação, comentários, deleção e colagem
      quanto a limites, overflow e estado após erro.
- [x] Adicionar verificações de overflow para somas e multiplicações usadas no
      cálculo dos buffers temporários citados.
- [x] Resolver ou classificar com justificativa cada diagnóstico estático em
      `file.c`.
- [x] Registrar correções e validações feitas para cada achado confirmado.

### Registro de continuação

- As chamadas atuais de `file_insert_newline` são `editor_insert_newline` e
  seus auxiliares em `action.c`, além da colagem multiline em `file.c`. Os
  chamadores preparam a posição a partir do cursor; a validação local continua
  em aberto até concluir a revisão das pré-condições.
- `file_save` foi corrigido com temporário + `fsync` + rename e fallback
  in-place; a estratégia e as limitações estão documentadas na seção
  correspondente. A validação em FreeBSD 15.1 passou em `test`,
  `test-sanitize` e integração PTY, incluindo testes de cópia de extended
  attribute (`USER`) e de rearme do watcher kqueue. POSIX ACLs no FreeBSD não
  são copiadas.
- As somas e multiplicações de tamanho em merge, indentação, deleção multiline
  e cópia de seleção agora são verificadas. A seleção também valida os limites
  antes de subtrair posições; overflow e falta de memória têm diagnósticos
  distintos. Essas mudanças foram validadas por build, sanitizers, integração
  PTY e análise estática em Linux e FreeBSD.
- A revisão de leitura/sincronização e edição foi concluída para os caminhos
  cobertos: `read_file` não deixa ponteiro pendente quando `realloc` recebe
  tamanho zero, e os seis helpers de edição tratam explicitamente resultado
  vazio. `gcc -fanalyzer` e `scan-build` não reportam mais achados em
  `src/file/file.c`; os dois dead stores de `file_save_atomic` foram removidos.
  A validação passou em `make test`, `make test-sanitize`,
  `make test-integration`, `make format-check` e Valgrind no Linux, e em
  `gmake test`, `gmake test-sanitize` e integração PTY no FreeBSD 15.1.
- O contrato de limites de `file_insert_newline` foi validado e documentado:
  entradas fora do arquivo ou além do fim da linha retornam erro antes da
  aritmética, com cobertura dedicada.
- A revisão de comentários foi concluída para os caminhos cobertos por
  `file_comment_line` e `file_comment_selection`: as operações validam
  argumentos/limites, usam o índice final correto ao remover o marcador e não
  leem além do fim da linha quando o marcador não tem espaço. Linhas vazias em
  seleções são tratadas explicitamente. `file_init`/`file_free` agora limpam o
  estado completo de `File`. Validação: `make test`, `env -u LD_PRELOAD make
  test-sanitize`, `make test-integration`, `make format-check`, Valgrind,
  `gcc -fanalyzer` e `scan-build` em Linux; `gmake test`, `gmake test-sanitize`
  e `python3.12 tests/integration_editor.py ./build/nyt_integration` em
  FreeBSD 15.1.

---

## Acompanhamento: UTF-8 grapheme-lite (não quebrar render/cursor)

Status geral: **em andamento (parcial implementado)**.

### Motivação

Ao abrir `test_files/emojis.txt` (`☺️` = `U+263A` + `U+FE0F`) o cursor consegue
parar entre codepoints do mesmo grapheme visual e a renderização/numeração de
linhas pode desalinharem. Causa provável: o editor trata índice/largura por
codepoint (`wcwidth` por codepoint, em `src/util/types/cursor.c`) enquanto o
terminal pode renderizar o cluster com largura visual diferente. O render
(`src/editor/render/render.c`) emite os codepoints mas avança `screen_x`
pela soma por codepoint; o padding/CUP usam essa largura lógica. Não é bug de
memória (Valgrind limpo).

### Decisão (escopo deliberadamente pequeno)

- Não adicionar dependência externa (sem `utf8proc`/libgrapheme).
- Não implementar UAX #29 completo.
- Não "normalizar" removendo codepoints do buffer (não corromper conteúdo).
- Manter `u32string` UTF-32 e índices internos por codepoint (compatível com
  cursor/histórico/lexer/busca).
- Implementar heurística **grapheme-lite** para evitar cursor dentro de cluster e
  evitar drift de largura/scroll/render.
- Documentar limitação (suporte parcial de emoji/scripts complexos).

### Modelo proposto

- `Position.x` continua sendo índice de codepoint, mas deve cair em fronteira de
  grapheme (ou fim da linha).
- Navegação/edição/mouse/seleção movem por fronteira de cluster.
- Medição (`file_to_screen_x`/`screen_to_file_x`) e render avançam por cluster:
  todos os codepoints do cluster são emitidos, mas a largura de tela avança uma
  vez pela largura do cluster.
- A mesma função de largura de cluster deve ser usada por cursor, scroll,
  render, prompt e window.

### Dados Unicode (UAX #29 GB, Unicode 17.0.0)

Decisão: implementar **grapheme cluster boundaries (GB) do UAX #29** (não
word/sentence boundaries). Sem libs externas. Os dados UCD são fonte para gerar
tabelas C compactas em build/atualização; não há parse de `.txt` em runtime.

Arquivos baixados em `unicode17/` (UCD 17.0.0, `https://www.unicode.org/Public/17.0.0/ucd/`):
- `auxiliary/GraphemeBreakProperty.txt` -> `Grapheme_Cluster_Break` (GB3-GB13/GB999)
- `emoji/emoji-data.txt` -> `Extended_Pictographic` (GB11)
- `DerivedCoreProperties.txt` -> `Indic_Conjunct_Break` (InCB: Consonant/Extend/Linker) (GB9c)
- `auxiliary/GraphemeBreakTest.txt` -> conformance oficial (teste)
- `ReadMe.txt` + `license.txt` (Unicode License V3) -> proveniência/licença

Ver `unicode17/README.md`. Os `.txt` completos ficam como fonte/proveniência; o
binário deve conter apenas tabelas geradas para `GCB + Extended_Pictographic + InCB`.

Implementação aplicada (GB completo para grapheme clusters):
- `scripts/gen_unicode_gb.py` gera `src/util/unicode_gb_data.h` (ranges GCB/ExtPict/InCB).
- `src/util/unicode.c` usa lookup binário nessas tabelas e aplica GB3-GB999
  (CR/LF, Control, Hangul L/V/T/LV/LVT, Extend/ZWJ, SpacingMark, Prepend, GB9c
  Indic conjunct com InCB, GB11 ExtPict+ZWJ, GB12/13 RI por paridade).
- API pública existente mantida (`unicode_next/prev_grapheme`, `unicode_cluster_width/at`,
  `file_to_screen_x/screen_to_file_x` via cursor/unicode). Largura de terminal
  continua política separada (não definida pelo UAX #29).
- Conformance: `tests/test_unicode_gb.c` gerado a partir de
  `unicode17/GraphemeBreakTest.txt` (766 casos, Unicode 17.0.0) e integrado ao
  `make test`.
- Manutenção: `make unicode-data` regenera as tabelas e `make unicode-test-data`
  regenera o teste C de conformance (`tests/test_unicode_gb.c`) a partir de
  `unicode17/`, ambos reaplicando `clang-format` quando disponível. `README.md`
  documenta os requisitos de terminal (locale UTF-8, ANSI/VT, mouse xterm
  opcional, shaping/fonte para clusters e largura consistente) e
  `LIMITATIONS.md` separa segmentação UAX #29 de shaping/largura dependentes do
  terminal.

## 07/12/26 - Lua API / window() (milestone ROADMAP)

- Revisão da API Lua (`src/plugins/lua_plugin.c`): corrigidos bugs encontrados
  na auditoria — `line_count()` retornava booleano em erro comum (agora retorna
  contagem real ou -1 para inválido/protótipo), `set_line_dirty(line)` usava
  índice/semântica errada (agora marca linha 1-based do arquivo atual como
  dirty), `close_file()`/`close_current_file()` reportavam sucesso mesmo quando
  o fechamento era negado (arquivo dirty sem force), `set_name()` não atualizava
  prompt após rename bem-sucedido, `set_use_spaces()` não retornava resultado.
- Nova API `window(position, content, callback)` (ROADMAP): cria janela
  centralizada a partir de Lua. `content` aceita string (linhas por `\n`) ou
  tabela Lua de strings; `callback(index, line)` é opcional e recebe índice
  1-based/linha selecionada, retornando `0` manter aberta, `2` sair do programa,
  outro valor fecha. Falha se já existe janela ativa. O estado Lua do callback
  fica vivo apenas enquanto a janela Lua está ativa (limpeza em
  `editor_close_window()`/fechamento da janela), e a janela não é deixada com
  callback pendurado se o script falhar depois de criá-la.
- Helpers Lua pequenos adicionados: `has_window()` e `close_window()`.
- Limitação conhecida (compatível com ROADMAP): posição custom não foi exposta
  (apenas `"center"`/nil); a API Lua atual não expõe leitura de campos de
  tabela (`x/y`) de forma segura sem mais símbolos Lua, então preferi falhar de
  forma explícita em vez de aceitar input ambiguo.

### Heurística inicial (mínima)

Continuadores (anexam ao codepoint base anterior): combining marks comuns
(`U+0300..U+036F`, `U+1AB0..U+1AFF`, `U+1DC0..U+1DFF`, `U+20D0..U+20FF`,
`U+FE20..U+FE2F`), variation selectors (`U+FE00..U+FE0F`, `U+E0100..U+E01EF`),
ZWJ/ZWNJ (`U+200D`, `U+200C`) e skin tone modifiers (`U+1F3FB..U+1F3FF`).
Ampliar apenas se necessário (ex.: keycap `U+20E3`, tags).

Política de largura inicial: largura do cluster = largura do base; continuadores
não somam. Se o cluster contém `U+FE0F` (emoji presentation) ou `U+200D` (ZWJ),
forçar largura mínima 2 (heurística conservadora para evitar drift visual).
Controles mantêm regra atual (2 colunas/hex). Tab mantém regra atual.

### Checklist

- [x] Criar módulo dedicado de Unicode (`include/util/unicode.h`, `src/util/unicode.c`) e mover a lógica para lá.
- [x] Adicionar helpers de fronteira/largura de grapheme-lite (`is_continuation`, `next/prev_grapheme`, `cluster_width`).
- [x] Ajustar `file_to_screen_x`/`screen_to_file_x`/movimento de cursor para fronteiras de cluster.
- [x] Ajustar render do editor para iterar clusters e preencher clipping por cluster.
- [x] Ajustar prompt/window para usar a mesma largura por cluster.
- [x] Ajustar edição (backspace/delete/mouse/seleção) para não dividir cluster.
- [x] Adicionar testes/regressões automatizadas dedicadas (`☺️`, combining, ZWJ/VS16 básico, RI pair). (controle/tab já cobertos indiretamente; faltam casos PTY/render dedicados)
- [x] Documentar limitação no CHANGELOG (README segue pendente).
- [x] Rodar testes/sanitizers/format-check relevantes.

### Registro

- `include/util/unicode.h` + `src/util/unicode.c`: novo módulo Unicode (sem libs externas). Expõe classificação de continuação de cluster, largura por codepoint (`unicode_codepoint_width`) e operações por cluster (`unicode_next_grapheme`, `unicode_prev_grapheme`, `unicode_cluster_width`).
- Heurística grapheme-lite (não UAX #29 completo): base + continuadores (combining marks comuns, variation selectors, ZWJ/ZWNJ, skin tone modifiers, keycap combining). Extensões pragmáticas: após ZWJ consome o próximo codepoint não-continuador (sequências ZWJ comuns); RI+RI tratado como um cluster (flags). Clusters com `U+FE0F` ou `U+200D` forçam largura mínima 2 (conservador para evitar drift).
- `src/util/types/cursor.c`: passou a delegar fronteiras/largura para o módulo Unicode, mantendo a API existente usada pelo editor. Adicionado `cursor_snap_to_grapheme()` para normalizar cursor que caia dentro de cluster.
- `src/editor/input/input.c`, `src/editor/input/window.c`, `src/editor/core/prompt.c`, `src/window/window.c`: após clamp, cursor é encaixado em fronteira de grapheme.
- `src/editor/core/action/selection.c`: scroll horizontal passou a usar `grapheme_cluster_width()` (antes media 1 codepoint).
- `src/editor/core/action/edit.c`: delete-to-end-of-line/left também normaliza cursor para fronteira de cluster antes de montar seleção.
- `src/file/file.c`: conversão tabs->spaces passou a avançar por cluster ao medir largura de não-tabs.
- `include/util/unicode.h` + `src/util/unicode.c`: adicionados `UnicodeCluster`/`UnicodeClusterView`, `unicode_cluster_at()` e `unicode_cluster_view()` para concentrar iteração por cluster e cálculo de clipping horizontal.
- `src/editor/render/render.c`, `src/editor/core/prompt.c`, `src/window/render.c`: renderização passou a consumir métricas de cluster via API da engine (decisão de largura/clipping unificada; estilo/gutter/borda permanecem locais).
- `tests/test_editor_types.c` e `tests/test_editor_interaction.c`: regressões para snap dentro de cluster, backspace/delete em cluster e API `unicode_cluster_at`/`unicode_cluster_view`.
- `src/editor/render/render.c`: render itera clusters, emite todos os codepoints do cluster e avança largura uma vez; clipping parcial continua preenchendo com espaços.
- `src/editor/core/prompt.c` e `src/window/render.c`: render/movimento/edição do prompt e render da janela passaram a usar largura/movimento por cluster.
- `src/editor/core/action/selection.c` e `src/editor/core/action/edit.c`: movimento esquerda/direita e backspace tratam cluster como unidade.
- `tests/test_editor_types.c`: casos de engine para `☺️` (`U+263A U+FE0F`), combining (`e+U+0301`), ZWJ simples e par Regional Indicator.
- Validação Linux: `make test` PASS, `env -u LD_PRELOAD make test-sanitize` PASS (`LD_PRELOAD=libgtk3-nocsd.so.0` exportado no shell), `make format-check` PASS. Smoke PTY manual: `test_files/emojis.txt` (`☺️`) não cria mais parada extra de cursor; `e+U+0301` avança como cluster.
- Validação FreeBSD 15.1 (VM `ssh freebsd-agent`, código sincronizado em `~/nyt`): `gmake -j4` OK, `gmake test` PASS. `gmake test-sanitize` falhou por limitação da plataforma (`AddressSanitizer: detect_leaks is not supported on this platform`), não por falha funcional do teste.

Limitações remanescentes: heurística não é UAX #29 completo (Hangul/Indic/prepend/GB9c/emoji sequences completas podem divergir); largura base ainda depende de `wcwidth` do libc/locale para o codepoint base; largura de emoji continua dependente do terminal; não há teste PTY dedicado para prompt/window.
