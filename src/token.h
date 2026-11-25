/**
 * Project: IFJ26
 *
 * @file token.h
 * @brief Tokens from the scanner
 *
 * @author David Žižlavský
 */

#ifndef TOKEN_H
#define TOKEN_H

/**
 * @brief Enum for all token types returned by scanner
 */
typedef enum
{
    // Identifiers and literals
    TOKEN_ID = 0, // Identifier
    TOKEN_INT_LITERAL,
    TOKEN_DOUBLE_LITERAL,
    TOKEN_STRING_LITERAL,

    // Key words
    TOKEN_KW_DEF,
    TOKEN_KW_DO,
    TOKEN_KW_DOUBLE,
    TOKEN_KW_ELSE,
    TOKEN_KW_IF,
    TOKEN_KW_IMPORT,
    TOKEN_KW_INT,
    TOKEN_KW_RETURN,
    TOKEN_KW_STRING,
    TOKEN_KW_THEN,
    TOKEN_KW_UNIT,
    TOKEN_KW_VAL,
    TOKEN_KW_VAR,
    TOKEN_KW_WHILE,

    // Extensions
    TOKEN_KW_BOOLEAN,
    TOKEN_KW_CASE,
    TOKEN_KW_CLASS,
    TOKEN_KW_EXTENSION,
    TOKEN_KW_FOR,
    TOKEN_KW_LIST,
    TOKEN_KW_MATCH,
    TOKEN_KW_TYPE,
    TOKEN_KW_TRUE,
    TOKEN_KW_FALSE,

    // Logic operators
    TOKEN_NOT,
    TOKEN_AND,
    TOKEN_OR,

    // Comparison operators
    TOKEN_EQUAL,
    TOKEN_NOT_EQUAL,
    TOKEN_LESS_THAN,
    TOKEN_LESS_OR_EQUAL,
    TOKEN_GREATER_THAN,
    TOKEN_GREATER_OR_EQUAL,

    // Math operators
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_MUL,
    TOKEN_DIV,

    // Others
    TOKEN_MAIN,          // '@main'
    TOKEN_ASSIGN,        // '='
    TOKEN_SEMICOLON,     // ';'
    TOKEN_DOT,           // '.'
    TOKEN_COLON,         // ':'
    TOKEN_COMMA,         // ','
    TOKEN_BRACKET_LEFT,  // '('
    TOKEN_BRACKET_RIGHT, // ')'
    TOKEN_LAMBDA_ARROW,  // => (LAMBDA)
    TOKEN_ARROW_LEFT,    // <- (CONTROL extension)
    TOKEN_UNDERSCORE,

    // Special tokens
    TOKEN_INDENT,
    TOKEN_DEDENT,
    TOKEN_EOL, // End of line
    TOKEN_EOF, // End of file

    // Keep EOF last in this enum for unit tests
} TokenType;

/**
 * @brief Token data structure
 */
typedef struct
{
    TokenType type;
    union {
        long long i;
        double d;
        char *s;
    } value;
    int line;
} Token;

// Constant returned by token_get_type_name if called for unnamed value
#ifndef TOKEN_UNNAMED
#define TOKEN_UNNAMED "?"
#endif

/**
 * @brief Returns name of the token type (for debugging)
 *
 * @param type Type of the token
 * @return Token type's name or TOKEN_UNNAMED value for invalid values
 */
const char *token_get_type_name(TokenType type);

/**
 * @brief If token holds string value, free the memory
 *
 * @param token Pointer to the token
 */
void token_free_string(Token *token);

#endif