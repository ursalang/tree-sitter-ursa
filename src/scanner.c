#include <tree_sitter/parser.h>
#include <wctype.h>

enum TokenType {
    AUTOMATIC_SEMICOLON,
    BLOCK_COMMENT,
    RAW_STRING_LITERAL,
    LINE_DOT,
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

// Skip white space and line comments.
static void skip_space_and_line_comments(TSLexer *lexer)
{
    for (;;) {
        while (iswspace(lexer->lookahead))
            skip(lexer);
        if (lexer->lookahead != '/')
            return;
        skip(lexer);
        if (lexer->lookahead != '/')
            return;
        while (!lexer->eof(lexer) && lexer->lookahead != '\n')
            skip(lexer);
    }
}

// Scan a `.' that is not part of a number, such as `.5'.
static bool scan_dot(TSLexer *lexer)
{
    if (lexer->lookahead != '.')
        return false;
    advance(lexer);
    return !iswdigit(lexer->lookahead);
}

static bool scan_line_dot(TSLexer *lexer)
{
    if (!scan_dot(lexer))
        return false;
    lexer->result_symbol = LINE_DOT;
    lexer->mark_end(lexer);
    return true;
}

// Whether there is a line break, a closing brace or the end of the input after any
// spaces, which are skipped.
static bool at_end_of_line(TSLexer *lexer)
{
    while (!lexer->eof(lexer) && lexer->lookahead != '\n' && iswspace(lexer->lookahead))
        skip(lexer);
    return lexer->eof(lexer) || lexer->lookahead == '}' || lexer->lookahead == '\n';
}

// This is called at the end of a line: see at_end_of_line.
static bool scan_automatic_semicolon(TSLexer *lexer, bool line_dot_valid)
{
    lexer->result_symbol = AUTOMATIC_SEMICOLON;

    if (lexer->eof(lexer) || lexer->lookahead == '}')
        return true;

    // A line that starts with `.' continues the expression before it.
    if (line_dot_valid) {
        while (iswspace(lexer->lookahead))
            skip(lexer);
        if (lexer->lookahead == '.') {
            // If this is not a dot, it starts a number.
            scan_line_dot(lexer);
            return true;
        }
        // If there are comments first, they must be scanned before the dot.
        skip_space_and_line_comments(lexer);
        return !scan_dot(lexer);
    }

    return true;
}

bool tree_sitter_ursa_external_scanner_scan(void *payload, TSLexer *lexer,
                                            const bool *valid_symbols)
{
    if (valid_symbols[AUTOMATIC_SEMICOLON]) {
        // A semicolon has no width.
        lexer->mark_end(lexer);
        if (at_end_of_line(lexer))
            return scan_automatic_semicolon(lexer, valid_symbols[LINE_DOT]);
    }

    bool line_start = false;
    while (iswspace(lexer->lookahead)) {
        line_start |= lexer->lookahead == '\n';
        skip(lexer);
    }

    if (valid_symbols[LINE_DOT] && line_start && lexer->lookahead == '.')
        return scan_line_dot(lexer);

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
