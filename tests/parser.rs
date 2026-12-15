use tree_sitter::{InputEdit, Node, Parser, Point, Query, QueryCursor, StreamingIterator, Tree};
use tree_sitter_notist as notist;

fn parser() -> Parser {
    let mut parser = Parser::new();
    parser.set_language(&notist::LANGUAGE.into()).unwrap();
    parser
}

fn parse(source: &str) -> Tree {
    let tree = parser().parse(source, None).unwrap();
    assert!(
        !tree.root_node().has_error(),
        "{source:?}: {}",
        tree.root_node().to_sexp()
    );
    tree
}

fn nodes<'a>(node: Node<'a>, kind: &str, result: &mut Vec<Node<'a>>) {
    if node.kind() == kind {
        result.push(node);
    }
    let mut cursor = node.walk();
    for child in node.children(&mut cursor) {
        nodes(child, kind, result);
    }
}

fn text_of<'a>(tree: &Tree, source: &'a str, kind: &str) -> Vec<&'a str> {
    let mut result = Vec::new();
    nodes(tree.root_node(), kind, &mut result);
    result.iter().map(|n| &source[n.byte_range()]).collect()
}

fn snapshot(node: Node<'_>, result: &mut Vec<(String, usize, usize, Point, Point, bool)>) {
    result.push((
        node.kind().to_owned(),
        node.start_byte(),
        node.end_byte(),
        node.start_position(),
        node.end_position(),
        node.is_missing(),
    ));
    let mut cursor = node.walk();
    for child in node.children(&mut cursor) {
        snapshot(child, result);
    }
}

#[test]
fn examples_and_code_grammar_parse_cleanly() {
    let src = include_str!("../examples/current.not");
    let tree = parse(src);
    let fns = text_of(&tree, src, "function_declaration");
    assert!(fns.len() >= 6);
    assert!(
        parser()
            .parse("let x = 1;", None)
            .unwrap()
            .root_node()
            .has_error()
    );
}

#[test]
fn queries_compile_for_notist_code() {
    let language = notist::LANGUAGE.into();
    for query in [
        notist::HIGHLIGHTS_QUERY,
        notist::INJECTIONS_QUERY,
        notist::FOLDS_QUERY,
        notist::INDENTS_QUERY,
        notist::OUTLINE_QUERY,
        notist::BRACKETS_QUERY,
    ] {
        Query::new(&language, query).unwrap();
    }
}

#[test]
fn content_literals_classify_inline_and_block_markdown() {
    let src = "fn demo(x: Inline) -> Block {\n  let a = [Hello #x];\n  [\n    ## Title\n\n    #a\n  ]\n}\n";
    let tree = parse(src);
    assert_eq!(text_of(&tree, src, "markdown_inline_content"), ["Hello #x"]);
    assert_eq!(text_of(&tree, src, "markdown_block_content").len(), 1);
}

#[test]
fn methods_generics_and_sequential_statements_parse() {
    let src = r#"
import "./ops.not" as ops;
import "./ops.not": inc, add as sum;

fn Int.double(self) -> Int {
  let x = self + self;
  ops.inc(x);
  x
}

fn apply(f: fn(Int) -> Int, x: Int) -> Int {
  f(x)
}

fn decorate<C: Type>(c: C) -> C
where C == Inline || C == Block
{
  match C {
    Inline => strong[#c],
    Block => callout("note")[ #c ],
    _ => compile_error("bad"),
  }
}
"#;
    let tree = parse(src);
    let query = Query::new(&notist::LANGUAGE.into(), notist::OUTLINE_QUERY).unwrap();
    let mut cursor = QueryCursor::new();
    let mut names = Vec::new();
    let mut matches = cursor.matches(&query, tree.root_node(), src.as_bytes());
    while let Some(m) = matches.next() {
        for cap in m.captures {
            if query.capture_names()[cap.index as usize] == "name" {
                names.push(&src[cap.node.byte_range()]);
            }
        }
    }
    assert_eq!(names, ["Int.double", "apply", "decorate"]);
}

#[test]
fn structs_literals_paths_and_outline_parse() {
    let src = r#"
struct Wide;
struct Tag(String);
struct Measure(String = "wide");
struct Agent {
  human: Bool = false,
  prompt: String = "",
  cover: Path = p"./cover.png",
}

fn Agent.is_locked(self) -> Bool {
  self.human
}

fn demo(flag: Bool, items: List<Int>) -> Bool {
  let w = Wide;
  let t = Tag("rust");
  let a0 = Agent {};
  let a1 = Agent { human: true };
  let d = Data { title: "Spec", data-level: "1" };
  let p = p".".join("assets");
  let branch = if flag { a1.human } else { a0.human };
  let mapped = for x in items { x + 1 };
  let grouped = if (Agent { human: true }).human { t.0 == "rust" } else { false };
  w == Wide && branch && grouped && d.len() == 2 && mapped.len() == 0 && p == p"./assets"
}
"#;
    let tree = parse(src);
    assert_eq!(text_of(&tree, src, "struct_declaration").len(), 4);
    assert_eq!(text_of(&tree, src, "struct_literal").len(), 4);
    assert_eq!(
        text_of(&tree, src, "path_literal"),
        ["p\"./cover.png\"", "p\".\"", "p\"./assets\""]
    );
    assert_eq!(text_of(&tree, src, "tuple_index"), ["0"]);
    let query = Query::new(&notist::LANGUAGE.into(), notist::OUTLINE_QUERY).unwrap();
    let mut cursor = QueryCursor::new();
    let mut names = Vec::new();
    let mut matches = cursor.matches(&query, tree.root_node(), src.as_bytes());
    while let Some(m) = matches.next() {
        for cap in m.captures {
            if query.capture_names()[cap.index as usize] == "name" {
                names.push(&src[cap.node.byte_range()]);
            }
        }
    }
    assert_eq!(
        names,
        ["Wide", "Tag", "Measure", "Agent", "Agent.is_locked", "demo"]
    );
}

#[test]
fn incremental_edits_match_fresh_parses() {
    let mut p = parser();
    let old = "fn a() -> Int { 1 }\nfn b() -> Int { 2 }\n";
    let mut tree = p.parse(old, None).unwrap();
    let new = "fn a() -> Int { 100 }\nfn b() -> Int { 2 }\n";
    tree.edit(&InputEdit {
        start_byte: 16,
        old_end_byte: 17,
        new_end_byte: 19,
        start_position: Point::new(0, 16),
        old_end_position: Point::new(0, 17),
        new_end_position: Point::new(0, 19),
    });
    let edited = p.parse(new, Some(&tree)).unwrap();
    let fresh = p.parse(new, None).unwrap();
    let mut a = Vec::new();
    let mut b = Vec::new();
    snapshot(edited.root_node(), &mut a);
    snapshot(fresh.root_node(), &mut b);
    assert_eq!(a, b);
}
