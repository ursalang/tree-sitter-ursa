/**
 * Tree-sitter grammar for Ursa
 * © 2023-2026 Reuben Thomas
 * It is distributed under the ISC licence.
 */

// The reference grammar is:
// https://github.com/ursalang/ursa/blob/main/src/grammar/ursa.ohm

module.exports = grammar({
  name: 'ursa',

  extras: $ => [
    $.line_comment,
    $.block_comment,
    /[\s]/,
  ],

  externals: $ => [
    $._automatic_semicolon,
    $.block_comment,
    $.raw_string_literal,

    // These have no width. Each comes before a line that continues the expression
    // before it, because it starts with an operator of that kind. There is one for
    // each precedence, so that the parser knows which expression is continued.
    $._line_dot,
    $._line_logic,
    $._line_bitwise,
    $._line_compare,
    $._line_sum,
    $._line_product,
    $._line_power,
    $._line_assign,

    // This has no width either. It comes before a line that is the value of the
    // `break', `return' or `yield' before it.
    $._line_value,
  ],

  conflicts: $ => [
    [$.let, $.let], [$.if, $.if],
    [$._path, $._primary], [$._path, $.type_member], [$._path, $._primary, $.type_member],
  ],

  rules: {
    module: $ => seq(
      optional($._shebang),
      optional($._sequence),
    ),

    _shebang: $ => alias(token(seq('#!', /.*/)), $.line_comment),

    _path: $ => sep1($.identifier, token.immediate('.')),

    _sequence: $ => seq(sep1($.statement, $._sc), optional($._sc)),

    _asm_sequence: $ => seq(sep1($._asm_statement, $._sc), optional($._sc)),

    _asm_statement: $ => choice(
      $.asm_instruction,
      $._primary,
    ),

    asm_instruction: $ => repeat1(prec(2, $.identifier)),

    _asm_block: $ => seq('{', optional($._asm_sequence), '}'),

    block: $ => seq('{', optional($._sequence), '}'),

    statement: $ => choice(
      $.let,
      $.use,
      $.struct_decl,
      $.enum_decl,
      $.trait_decl,
      $.type_alias,
      $.impl,
      $.break,
      $.continue,
      $.return,
      $._exp,
    ),

    // Spell out the rule with and without 'and' and add it to 'conflicts'
    // in order to prevent the use of '_automatic_semicolon' from making `if
    // let {…}\nand let {…}` from parsing as `let {…};and let {…}` and hence
    // giving an error.
    // FIXME: if I factor out the common prefix of the two arguments to
    // choice, as in 'if', the tests fail.
    let: $ => choice(
      seq(
        choice('let', 'var'),
        field('identifier', $.identifier),
        optional($.type_annotation),
        '=',
        choice(
          // This alternative stops `and' after an operand from always being taken
          // as an operator.
          field('value', $._operand),
          seq(field('value', $._exp), optional($._automatic_semicolon)),
        ),
        seq('and', $.let),
      ),
      seq(
        choice('let', 'var'),
        field('identifier', $.identifier),
        optional($.type_annotation),
        '=',
        field('value', $._exp),
      ),
    ),

    use: $ => prec.right(seq('use', $._path)),

    struct_decl: $ => seq(
      'struct',
      field('name', $.identifier),
      optional($.type_params),
      braced($.struct_member, $._sc),
    ),

    struct_member: $ => seq(
      optional('var'),
      field('name', $.identifier),
      optional($.type_annotation),
      optional(seq('=', field('default', $._exp))),
    ),

    enum_decl: $ => seq(
      'enum',
      field('name', $.identifier),
      optional($.type_params),
      braced($.variant, $._sc),
    ),

    variant: $ => seq(
      field('name', $.identifier),
      optional(braced($.struct_member, $._sc)),
    ),

    trait_decl: $ => seq(
      'trait',
      field('name', $.identifier),
      optional($.type_params),
      optional($.super_traits),
      braced($.method_decl, $._sc),
    ),

    type_alias: $ => seq(
      'typealias',
      field('name', $.identifier),
      optional($.type_params),
      '=',
      field('type', $.type),
    ),

    super_traits: $ => seq(':', sep1($.named_type, '+')),

    method_decl: $ => seq(
      optional('pub'),
      field('name', $.identifier),
      ':',
      $.fn_type,
      optional($.block),
    ),

    impl: $ => seq(
      'impl',
      optional($.type_params),
      $.named_type,
      optional(seq('for', $.named_type)),
      braced($.method, $._sc),
    ),

    method: $ => seq(
      optional('pub'),
      field('name', $.identifier),
      ':',
      $.fn_type,
      $.block,
    ),

    _sc: $ => choice($._automatic_semicolon, ';'),

    _primary: $ => choice(
      $.identifier,
      $.void,
      $.bool,
      $.string,
      $.raw_string_literal,
      $.byte_string,
      $.number,
      $.fn,
      seq('(', $._exp, ')'),
      $.typed_exp,
      $.list,
      $.map,
      $.object,
      $.type_member,
      $.block,
    ),

    // An expression annotated with its type.
    typed_exp: $ => seq('(', field('value', $._exp), $.type_annotation, ')'),

    // An expression that can be an operand, or be called.
    _operand: $ => choice(
      $._primary,
      $.binary_exp,
      $.is_exp,
      $.unary_exp,
      $.call,
      $.property_exp,
    ),

    _exp: $ => choice(
      $._operand,
      $.if,
      $.match,
      $.for,
      $.loop,
      $.assignment,
      $.await,
      $.launch,
      $.yield,
      $.asm,
    ),

    _value: $ => seq(optional($._line_value), $._exp),

    break: $ => prec.right(seq('break', optional($._value))),
    continue: () => 'continue',

    return: $ => prec.right(seq('return', optional($._value))),

    await: $ => prec.right(seq('await', $._exp)),
    launch: $ => prec.right(seq('launch', $._exp)),
    yield: $ => prec.right(seq('yield', optional($._value))),

    // Spell out the rule with and without 'else' and add it to 'conflicts'
    // in order to prevent the use of '_automatic_semicolon' from making `if
    // foo {…}\nelse {…}` from parsing as `if foo {…};else {…}` and hence
    // giving an error.
    _if: $ => seq(
      'if',
      $._exp,
      $.block,
    ),
    if: $ => choice(
      seq(
        $._if,
        optional($._automatic_semicolon),
        seq('else', choice($.block, $.if)),
      ),
      $._if,
    ),

    match: $ => seq(
      'match',
      field('value', $._exp),
      braced($.match_arm, $._sc),
    ),

    match_arm: $ => seq(
      $.pattern,
      '=>',
      $._exp,
    ),

    pattern: $ => choice(
      'else',
      seq(
        $._path,
        optional(braced($.pattern_member, $._sc)),
      ),
    ),

    pattern_member: $ => seq(
      field('name', $.identifier),
      optional(seq('=', field('member', $.identifier))),
    ),

    fn: $ => seq(
      $.fn_type,
      $.block,
    ),

    fn_type: $ => seq(
      choice('fn', 'gen'),
      optional($.type_params),
      $.params,
      optional($.type_annotation),
    ),

    params: $ => seq(
      '(',
      sep(seq($.identifier, optional($.type_annotation)), ','),
      optional(','),
      ')',
    ),

    loop: $ => seq('loop', $.block),

    for: $ => seq(
      'for',
      field('identifier', $.identifier),
      'in',
      field('iterator', $._exp),
      $.block,
    ),

    asm: $ => seq('asm', $._asm_block),

    list: $ => seq('[', sep($._exp, ','), optional(','), ']'),

    map: $ => prec(2, seq('{', sep(seq($._exp, ':', $._exp), ','), optional(','), '}')),

    // This rule is complicated by the need not to match `{}` (which is any empty map).
    // Match an object with at least one member, or containing just `;`.
    // We do not match $._sc because external symbols are matched preferentially, and that would mean
    // we could not use precedence to force `map` to be preferred to `object`.
    object: $ => prec(1,
      choice(
        seq(optional(choice($.named_type, $.type_member)), '{', sep1($.member, $._sc), $._sc, '}'),
        seq('{', ';', '}'),
        // A struct literal with no members.
        seq(choice($.named_type, $.type_member), '{', '}'),
      ),
    ),

    // An associated function or variant of a type given type arguments, such
    // as `Stack<Num>.new' or `Option<Num>.None'.
    type_member: $ => seq(
      $.identifier,
      $.type_args,
      token.immediate('.'),
      alias($.identifier, $.property_identifier),
    ),

    member: $ => seq($.identifier, '=', $._exp),

    assignment: $ => prec.right(seq(
      choice($._primary, $.property_exp, $.call),
      optional($._line_assign),
      ':=',
      $._exp,
    )),

    binary_exp: $ => choice(
      prec.left(1, seq($._operand, operator($._line_logic, 'or', 'and'), $._operand)),
      prec.left(3, seq($._operand, operator($._line_bitwise, '&', '^', '|', '<<', '>>', '>>>'), $._operand)),
      // Prefer a struct literal with type arguments to comparisons.
      prec.dynamic(-1, prec.left(4, seq($._operand, operator($._line_compare, '==', '!=', '<', '<=', '>', '>='), $._operand))),
      prec.left(5, seq($._operand, operator($._line_sum, '+', '-'), $._operand)),
      prec.left(6, seq($._operand, operator($._line_product, '*', '/', '%'), $._operand)),
      prec.left(7, seq($._operand, operator($._line_power, '**'), $._operand)),
    ),

    is_exp: $ => prec.left(4, seq(
      field('value', $._operand),
      choice('is', seq($._line_compare, field('line_start', 'is'))),
      field('pattern', alias($._is_pattern, $.pattern)),
    )),

    _is_pattern: $ => prec.right(seq(
      $.identifier,
      optional(seq(token.immediate('.'), $.identifier)),
    )),

    unary_exp: $ => choice(
      prec.left(2, seq('not', $._operand)),
      prec.left(8, seq(choice('~', '+', '-'), $._operand)),
    ),

    call: $ => prec.left(9, seq(field('function', $._operand), '(', sep($._exp, ','), optional(','), ')')),

    property_exp: $ => prec.right(10, seq(
      $._operand,
      $._dot,
      sep1(alias($.identifier, $.property_identifier), $._dot)
    )),

    // The first alternative is the token that `_path' uses.
    _dot: $ => choice(
      token.immediate('.'),
      '.',
      seq($._line_dot, field('line_start', '.')),
    ),

    identifier: $ => /[\p{ID_Start}_]\p{ID_Continue}*/,

    // A `.' is only part of a number if a digit follows it: `3.toString()' is a
    // method invocation.
    number: $ => /[+-]?(0x[0-9a-fA-F]+|0b[01]+|([0-9]*\.)?[0-9]+(e[+-]?[0-9]+)?i?)/,

    bool: () => choice('false', 'true'),

    void: () => 'void',

    // FIXME: Here we tolerate unescaped newlines in string literals.
    string: $ => seq(
      '"',
      repeat(choice(
        $._unescaped_string_fragment,
        $._escape_sequence
      )),
      '"'
    ),

    byte_string: $ => seq(
      'b"',
      repeat(choice(
        $._unescaped_string_fragment,
        $._escape_sequence
      )),
      '"'
    ),

    // Workaround to https://github.com/tree-sitter/tree-sitter/issues/1156
    // We give names to the token() constructs containing a regexp
    // so as to obtain a node in the CST.
    _unescaped_string_fragment: $ =>
      token.immediate(prec(1, /[^"\\]+/)),

    _escape_sequence: $ => token.immediate(seq(
      '\\',
      choice(
        /[^xu0-7]/,
        /[0-7]{1,3}/,
        /x[0-9a-fA-F]{2}/,
        /u[0-9a-fA-F]{4}/,
        /u\{[0-9a-fA-F]+\}/
      )
    )),

    named_type: $ => seq(
      $._path,
      optional($.type_args),
    ),

    type: $ => choice(
      sep1($.named_type, '+'),
      $.fn_type,
    ),

    type_params: $ => seq(
      '<',
      sep($.type_param, ','),
      optional(','),
      '>',
    ),

    type_param: $ => seq(
      $.identifier,
      optional($.type_annotation),
    ),

    type_args: $ => seq(
      '<',
      sep($.type, ','),
      optional(','),
      '>',
    ),

    named_type_annotation: $ => seq(':', $.named_type),
    type_annotation: $ => seq(':', $.type),
    fn_type_annotation: $ => seq(':', $.fn_type),

    comment: $ => choice(
      $.line_comment,
      $.block_comment,
    ),

    line_comment: () => token(seq('//', /.*/)),
  },
});

// A list of items in braces, separated by and optionally followed by
// `sep`. The separator may only follow an item, so that an automatic
// semicolon is not inserted after the opening brace.
function braced(rule, sep) {
  return seq('{', optional(seq(sep1(rule, sep), optional(sep))), '}');
}

function sep1(rule, sep) {
  return seq(rule, repeat(seq(sep, rule)));
}

function sep(rule, sep) {
  return optional(sep1(rule, sep));
}

// An operator, which is in the field `line_start' if it starts a line. This is for
// formatting.
function operator(line_start, ...operators) {
  const op = operators.length > 1 ? choice(...operators) : operators[0]
  return choice(
    field('operator', op),
    seq(line_start, field('line_start', op)),
  )
}
