#include <tree_sitter/parser.h>
#include <wctype.h>

enum TokenType {
    AUTOMATIC_SEMICOLON,
    BLOCK_COMMENT,
    RAW_STRING_LITERAL,
    // Markers before a line that starts with an operator: see grammar.js.
    LINE_DOT,
    LINE_LOGIC,
    LINE_BITWISE,
    LINE_COMPARE,
    LINE_SUM,
    LINE_PRODUCT,
    LINE_POWER,
    LINE_ASSIGN,
    NOT_AN_OPERATOR,
};

static void advance(TSLexer *lexer) {
  lexer->advance(lexer, false);
}

void *tree_sitter_ursa_external_scanner_create()
{
    return NULL;
}

void tree_sitter_ursa_external_scanner_destroy(void *p)
{
}

void tree_sitter_ursa_external_scanner_reset(void *p)
{
}

unsigned tree_sitter_ursa_external_scanner_serialize(void *p, char *buffer)
{
    return 0;
}

void tree_sitter_ursa_external_scanner_deserialize(void *p, const char *b, unsigned n)
{
}

static void skip(TSLexer *lexer)
{
    lexer->advance(lexer, true);
}

// Skip the rest of a block comment, after the opening `/' and `*'. Block comments can
// be nested.
static void skip_block_comment(TSLexer *lexer)
{
    for (unsigned depth = 1; depth > 0 && !lexer->eof(lexer);) {
        int32_t c = lexer->lookahead;
        skip(lexer);
        if (c == '*' && lexer->lookahead == '/') {
            skip(lexer);
            depth--;
        } else if (c == '/' && lexer->lookahead == '*') {
            skip(lexer);
            depth++;
        }
    }
}

// Skip white space and comments. Return true if there is a `/' after them that does
// not start a comment; it is skipped too.
static bool skip_space_and_comments(TSLexer *lexer)
{
    for (;;) {
        while (iswspace(lexer->lookahead))
            skip(lexer);
        if (lexer->lookahead != '/')
            return false;
        skip(lexer);
        if (lexer->lookahead == '/') {
            while (!lexer->eof(lexer) && lexer->lookahead != '\n')
                skip(lexer);
        } else if (lexer->lookahead == '*') {
            skip(lexer);
            skip_block_comment(lexer);
        } else
            return true;
    }
}

// Skip a word, and return whether it is one of two given words.
static bool skip_word(TSLexer *lexer, const char *word1, const char *word2)
{
    bool is_word1 = true, is_word2 = true;
    unsigned i = 0;
    for (; iswalnum(lexer->lookahead) || lexer->lookahead == '_' || lexer->lookahead > 127; i++) {
        is_word1 = is_word1 && word1[i] != '\0' && lexer->lookahead == word1[i];
        is_word2 = is_word2 && word2[i] != '\0' && lexer->lookahead == word2[i];
        skip(lexer);
    }
    return (is_word1 && word1[i] == '\0') || (is_word2 && word2[i] == '\0');
}

// Return the marker for the operator that comes after any white space and comments, or
// NOT_AN_OPERATOR.
static enum TokenType find_operator(TSLexer *lexer)
{
    if (skip_space_and_comments(lexer))
        return LINE_PRODUCT;

    int32_t c = lexer->lookahead;
    switch (c) {
    case '.':
        // A `.' before a digit starts a number, such as `.5'.
        skip(lexer);
        return iswdigit(lexer->lookahead) ? NOT_AN_OPERATOR : LINE_DOT;
    case '&':
    case '^':
    case '|':
        return LINE_BITWISE;
    case '<':
    case '>':
        skip(lexer);
        return lexer->lookahead == c ? LINE_BITWISE : LINE_COMPARE;
    case '=':
    case '!':
        skip(lexer);
        return lexer->lookahead == '=' ? LINE_COMPARE : NOT_AN_OPERATOR;
    case '+':
    case '-':
        return LINE_SUM;
    case '%':
        return LINE_PRODUCT;
    case '*':
        skip(lexer);
        return lexer->lookahead == '*' ? LINE_POWER : LINE_PRODUCT;
    case ':':
        skip(lexer);
        return lexer->lookahead == '=' ? LINE_ASSIGN : NOT_AN_OPERATOR;
    case 'i':
        return skip_word(lexer, "is", "is") ? LINE_COMPARE : NOT_AN_OPERATOR;
    case 'o':
        return skip_word(lexer, "or", "or") ? LINE_LOGIC : NOT_AN_OPERATOR;
    case 'a':
        if (!skip_word(lexer, "and", "and"))
            return NOT_AN_OPERATOR;
        // The `and' of mutually recursive declarations is not an operator.
        skip_space_and_comments(lexer);
        return skip_word(lexer, "let", "var") ? NOT_AN_OPERATOR : LINE_LOGIC;
    default:
        return NOT_AN_OPERATOR;
    }
}

// Scan a marker, if the next line starts with an operator that can continue the
// expression before it.
static bool scan_line_operator(TSLexer *lexer, const bool *valid_symbols)
{
    enum TokenType marker = find_operator(lexer);
    if (marker == NOT_AN_OPERATOR || !valid_symbols[marker])
        return false;
    lexer->result_symbol = marker;
    return true;
}

bool tree_sitter_ursa_external_scanner_scan(void *payload, TSLexer *lexer,
                                            const bool *valid_symbols)
{
    // A semicolon or marker has no width.
    lexer->mark_end(lexer);
    while (lexer->lookahead != '\n' && iswspace(lexer->lookahead))
        skip(lexer);

    if (valid_symbols[AUTOMATIC_SEMICOLON]) {
        if (lexer->eof(lexer) || lexer->lookahead == '}') {
            lexer->result_symbol = AUTOMATIC_SEMICOLON;
            return true;
        }
        if (lexer->lookahead == '\n') {
            if (!scan_line_operator(lexer, valid_symbols))
                lexer->result_symbol = AUTOMATIC_SEMICOLON;
            return true;
        }
    }

    bool line_start = lexer->lookahead == '\n';
    while (iswspace(lexer->lookahead))
        skip(lexer);

    // If there is a comment first, scan it, as there may be no operator after it.
    if (valid_symbols[LINE_DOT] && line_start && lexer->lookahead != '/')
        return scan_line_operator(lexer, valid_symbols);

    if (
        valid_symbols[RAW_STRING_LITERAL] &&
        (lexer->lookahead == 'r' || lexer->lookahead == 'b')
        ) {
        lexer->result_symbol = RAW_STRING_LITERAL;
        if (lexer->lookahead == 'b') advance(lexer);
        if (lexer->lookahead != 'r') return false;
        advance(lexer);

        unsigned opening_hash_count = 0;
        while (lexer->lookahead == '#') {
            advance(lexer);
            opening_hash_count++;
        }

        if (lexer->lookahead != '"') return false;
        advance(lexer);

        for (;;) {
            if (lexer->lookahead == 0) {
                return false;
            } else if (lexer->lookahead == '"') {
                advance(lexer);
                unsigned hash_count = 0;
                while (lexer->lookahead == '#' && hash_count < opening_hash_count) {
                    advance(lexer);
                    hash_count++;
                }
                if (hash_count == opening_hash_count) {
                    lexer->mark_end(lexer);
                    return true;
                }
            } else {
                advance(lexer);
            }
        }
    }

    if (lexer->lookahead == '/') {
        advance(lexer);
        if (lexer->lookahead != '*') return false;
        advance(lexer);

        bool after_star = false;
        unsigned nesting_depth = 1;
        for (;;) {
            switch (lexer->lookahead) {
            case '\0':
                return false;
            case '*':
                advance(lexer);
                after_star = true;
                break;
            case '/':
                if (after_star) {
                    advance(lexer);
                    after_star = false;
                    nesting_depth--;
                    if (nesting_depth == 0) {
                        lexer->result_symbol = BLOCK_COMMENT;
                        lexer->mark_end(lexer);
                        return true;
                    }
                } else {
                    advance(lexer);
                    after_star = false;
                    if (lexer->lookahead == '*') {
                        nesting_depth++;
                        advance(lexer);
                    }
                }
                break;
            default:
                advance(lexer);
                after_star = false;
                break;
            }
        }
    }

    return false;
}
