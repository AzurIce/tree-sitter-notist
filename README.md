# tree-sitter-notist

Tree-sitter parses Notist `.not` code modules (with embedded Markdown
content literals `[...]`), and `.nmd` / `.notmd` / opt-in `.md` Markdown
documents with Notist extensions (`@!{ ... }`, `@{ ... }`, `@Type`,
`@Type(...)`, `@Type { ... }`, `#import`, `#call`, `#(expr)`).

| File | Language | Grammar directory | Rust binding |
| --- | --- | --- | --- |
| `.not` | `notist` | `.` | `LANGUAGE` |
| `.nmd`, `.notmd` (opt-in `.md`) | `notist_markdown` | `notist-markdown` | `MARKDOWN_LANGUAGE` |
| injected Markdown inline content | `notist_markdown_inline` | `notist-markdown-inline` | `MARKDOWN_INLINE_LANGUAGE` |

`.not` parses Notist code modules (`import`, `struct`, `fn`, `fn Type.method`,
generics `<C: Type>` + `where` + `match`, `for`, `let`, `if/else`, struct
literals `C { x: 1 }`, `p"..."` path literals, parenthesized lists) and injects
`notist_markdown` / `notist_markdown_inline` inside `[...]` content literals
using the flank rule (`[inline]` vs `[ block ]`).

## Supported syntax

- Markdown headings, lists, quotes, pipe tables, emphasis, links, images, raw
  spans, fenced code blocks, and inline or block math.
- Notist line comments and nested block comments in code, including call
  arguments and annotation fields. In Markdown prose, link destinations and
  code spans, `//` and `/*` remain literal.
- `#module.name<ct>(args)[body]`, `#name[body]`, `#name` references and
  `#(expr)` interpolation. Call parts and path segments are adjacent.
  Notist checks where bare references are legal.
- Element annotations (`@`) and document annotations (`@!`). Both support
  unit, tuple and named structs, explicit `Data` dictionaries, and `{ ... }`
  shorthand.
- File-level `#import "relative.not" as name` and module `import` declarations,
  including member selection (`: name as alias, other`) and wildcard selection (`: *`).
- Shared literals: Unit `()`, Bool, integer/decimal numbers, adjacent negative
  numbers, grouping `(x)`, arrays `(,)` / `(x,)`, dicts `(:)` / `(key: value)`,
  and all four ordinary/raw inline/multiline string forms.
- Adjacent single-line Path literals (`p"./guide.not"`) in shared values, defaults,
  annotations and expressions. Path validation and source-relative binding belong
  to Notist, not the editor grammar.
- `.not` `fn` declarations with optional compile-time and ordinary parameter
  lists, required/optional/defaulted parameters, a `[children: Type]` mount,
  recursive qualified types, literal defaults, and trailing commas.
  Code keywords are reserved throughout Code. Hyphenated and Unicode
  identifiers work; adjacent `Content->Content` keeps `->` separate.
- `where` expression constraints between a function's return type and its body
  or semicolon, receiver methods such as `make_array().len()`, and finite
  `for element in array [content]` / `for element in array { code }` expressions.
  Both content frontends support the corresponding `#for` entry point.

```not
struct Tag(String);
struct Agent {
  human: Bool = false,
  cover: Path = p"./cover.png",
}

fn panel(title: String, open: Bool = false)[body: Block = blocks(())] -> Block;
fn math<C: Type = Inline>(text: String) -> C;
fn double(n: Int) -> Int { n * 2 }
```

Function bodies and call arguments support name/member references, calls,
immutable `let`, arithmetic/comparison/Bool operators, `if` / `else`, `match`,
`for`, `comptime`, collections and content literals. An attached `<` starts compile-time
arguments; comparison `<` must be separated from its left operand by trivia.
Parenthesize comparisons inside compile-time arguments. `use`, mutable state,
lambdas and closures are not part of current Code.

## Markdown frontend

The Markdown frontend uses CommonMark block/inline syntax with GFM tables and
strikethrough, extended with Notist calls, references, imports, annotations and
shared header expressions. `**strong**`, `*emphasis*`, `~~strike~~`, Markdown
headings, links, quotes, nested lists and code blocks retain Markdown syntax.
Code spans, fenced code, strings and math shield Notist markers.

```nmd
# Introduction

#panel(title: "Demo")[
## Nested Markdown

- **Hello** from #badge(text: "Notist")[*inline children*]
]
```

### Attribute annotations

```nmd
@!{ title: "Guide", cover: p"./cover.png" }
@!meta.Wide
@!meta.Agent {
  human: true,
}

@meta.Tag("rust")
@Data { id: "intro" }
# Introduction

See @Wide@Tag("a")@{ class: "hi" }**this text** and [docs](https://example.org).
```

A document annotation starts a line. Element annotations can stand on their
own before a block or attach to inline content. A bare inline unit needs an
immediate formatting delimiter, call or another valid annotation. Tuple
arguments are adjacent to the type name. Horizontal space is allowed before
a named body. Each segment of an annotation path uses ASCII letters, digits
and underscores, beginning with a letter or underscore.

The boundary before `@` uses Unicode letters and numbers plus underscore.
Email addresses, `contact @Alice`, `@Bob (lead)` and `中文@Tag(1)` stay prose.
Highlight queries capture the marker as `@attribute`, the type path as
`@type` and the dictionary keys as `@property`.

### Injections

Register **both** Markdown languages and their `injections.scm` queries. The
block grammar injects inline regions, table cells and standalone Notist
constructs into `notist_markdown_inline`. A call body with whitespace on both
sides (`[ body ]`) injects `notist_markdown`; other bodies (`[body]`) inject
`notist_markdown_inline`, recursively. Parsing only the block grammar gives
opaque `inline` and `notist_block` nodes; Rust applications must follow the
injection queries using included ranges to obtain the full tree. The integration
tests show this traversal and honor the queries' `injection.include-children`
settings.

File detection selects this frontend for `.nmd` and `.notmd`. Applications may
explicitly select it for `.md` or `.markdown`, as Notist itself does. Ordinary
Markdown file associations are left to the editor. HTML and fenced code languages
use their normal injections when those parsers are installed.

The vendored Markdown grammar is pinned to upstream v0.5.0; provenance and local
scanner changes are recorded in [vendor/tree-sitter-markdown/README.md](vendor/tree-sitter-markdown/README.md).
Unclosed code spans or math inside a call body can keep its payload opaque until
EOF while editing. Markdown table delimiters and container indentation follow
the upstream grammar and may differ from Notist's lowering diagnostics. Task
checkboxes, wikilinks and metadata frontmatter are not enabled.

## Native editor tree and boundaries

The syntax tree retains Markdown sections, table cells, Notist call bodies
and annotation boundaries. A bare URL stays prose. Markdown links and
autolinks expose their own URI nodes. Notist handles type checking, import
resolution, annotation attachment and diagnostics for incomplete input.

Each grammar has its own `highlights.scm`, `folds.scm`, `indents.scm`,
`outline.scm`, and `brackets.scm`. The Rust crate exports all three languages,
node type JSON and query sets, including the injection queries.

## Development

Use a C compiler, Node.js, Rust and Tree-sitter CLI 0.26.11. Generated C parsers
and Unicode tables are checked in; Rust consumers do not need Node or the CLI.
The [Tree-sitter documentation](https://tree-sitter.github.io/tree-sitter/creating-parsers/1-getting-started.html)
describes CLI installation.

```sh
nix develop
node scripts/generate.mjs
node scripts/test.mjs
cargo fmt --check
```

Alternatively install the development CLI with `npm ci`, then run
`npm run generate` and `npm test`. Corpus expectations live in `test/corpus/`
and each frontend's `test/corpus/` directory. Rust integration tests check node contents,
queries, recovery, and incremental edits against fresh trees including ranges.

```sh
tree-sitter parse -p . examples/current.not
tree-sitter parse -p notist-markdown examples/showcase.nmd
tree-sitter highlight examples/guide.notmd
cargo package --allow-dirty
```

`-p` explicitly selects a grammar without requiring global parser-directory
configuration. Highlighting uses `tree-sitter init-config` with this repository's
parent in `parser-directories` so the CLI can discover all injection languages.
`scripts/generate-unicode.mjs` regenerates identifier tables
using Node's Unicode `Alphabetic`/`Number` properties; the checked-in table
records its Unicode version. Regenerate it only when intentionally updating
Unicode data, then regenerate all parsers and run the tests.

Use the Tree-sitter CLI with a WASI SDK to build all three editor grammars.

```sh
npm run build:wasm
```

## License

Notist-specific code: MIT OR Apache-2.0. Vendored Markdown code and derived
Markdown parsers retain the upstream MIT license, included under `vendor/`.
