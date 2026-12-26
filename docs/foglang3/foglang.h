#pragma once

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <unistd.h>
#include <ctype.h>


typedef enum {
    NODE_NULL,
    NODE_NUMBER,
    NODE_STRING,
    NODE_BINARY,
    NODE_BAND,
    NODE_GIVET,
    NODE_IDENTIFIER,
    NODE_NAER,
    NODE_FOUG,
    NODE_TPOS,
    NODE_LIST,
    NODE_BOUL,
    NODE_FUNCTION_CALL,
    NODE_RETURN,
    NODE_ANNARS,
} NodeType;


typedef enum {
    LEFT_PAR,           // 0
    RIGHT_PAR,          // 1
    OP_ADD,             // 2
    OP_SUB,             // 3
    OP_MUL,             // 4
    OP_DIV,             // 5
    OP_MOD,             // 6
    OP_EXP,             // 7
    NUMBER,             // 8
    STRING,             // 9

    CMP_EQUALS,         // 10
    CMP_NOT_EQUALS,     // 11
    CMP_GREATER_THAN,   // 12
    CMP_LESS_THAN,      // 13


    IDENTIFIER, // 14

    TERMINATOR, // 15
    BAND,       // 16
    GIVET,      // 17
    FOUG,       // 18
    NAER,       // 19
    SVETS,      // 20
    JUNK,       // 21
    TPOS,       // 22
    BOUL,       // 23
    COMMA,      // 24
    RETURN,     // 25

    OPEN_BLOCK, // 26
    CLOSE_BLOCK,// 27

    LEFT_BRACKET,// 28
    RIGHT_BRACKET,//29

    FILE_END,   // 30
    ANNARS,     // 31
    OM,         // 32


} TokType;

typedef enum {

    ERR_MALLOC = 1,
    ERR_TYPE,
    ERR_MATH,
    ERR_INDEX,
    ERR_NAME,
    ERR_FILE,

} ErrorType;


typedef struct Node Node;
typedef struct UnnamedVariable UnnamedVariable;

typedef struct {
    UnnamedVariable* list;
    int len;
} List;

typedef struct
{
    char* string;
    int len;
} String;

typedef struct BultRet
{
    String buff;
    int import_line_count;
} BultRet;


typedef struct BultFileTypes {
    struct {
        char** arr;
        int cap;
        int top;
    } sax;
    struct {
        char** arr;
        int cap;
        int top;
    } gung;
    struct {
        char** arr;
        int cap;
        int top;
    } lib;
} BultFileTypes;

struct UnnamedVariable {

    NodeType type;

    union {
        struct {
            Node** list;
            int len;
        } list;
        double number;
        struct {
            char* string;
            int is_svets;
        } string;
    };
};





struct Node {

    NodeType type;

    union {
        struct {
            double value;
        } number;

        struct {
            char* string;
            int is_svets;
        } string;

        struct {
            int len;
            Node** list;
        } list;

        struct {
            char* name;
            Node* value;
            Node** indicies;
            int index_count;
        } band;

        struct {
            union {
                Node* condition;
                char** parameters;
            };
            char* function_name;
            Node* annars;
            Node** block;
            int statement_count;
        } block;

        struct {
            Node* left;
            Node* right;
            TokType op;
        } binary;

        struct {
            Node* string;
            int is_svets;
        } tpos;

        struct {
            Node* string;
            int is_svets;
            int is_junk;
        } foug;

        struct {
            char* name;
            Node** arguments;
        } function;

        struct {
            Node* value;
        } ret;

    };
};

typedef struct {
    TokType type;
    union {
        double value;
        struct {
            char* string;
            int is_svets;
        } string;
    };

} Token;



typedef struct {
    char* name;
    Node* value;
} Variable;

typedef struct {
    void *data;
    int element_size;
    int top;
    int capacity;
} Stack;

typedef struct {
    Variable* variables;
    int top;
    int capacity;
} Scope;

Stack scopes;
Stack return_values;
Stack return_pc;
Stack func_names;
Stack func_pc;


char *read_file(const char *filename);
void help(int argc, char **argv);
/*
    Compares two input lists list_1 and list_2. Returns 1 if their values are equal, and 0 if they aren't.
*/
int compare_lists(Node* list_1, Node* list_2);
void free_scope(Scope* scope);
void free_node(Node* node);
Node* clone_node(const Node* src);
void print_red(char* str, const int print_backslash);
Node* clone_variable_value(UnnamedVariable v);

char* tok_type_to_string(TokType type);
char* node_type_to_str(NodeType type);
void print_indent(int indent);
char* op_to_str(TokType op);
void print_ast_statement(Node* node, const char* prefix, int is_left);
void print_ast(Node** ast, const char* prefix, int is_left, int ast_size);
void print_tokens(Token* instructions, int instruction_amount);
void print_scope(Scope* scope);

Node* make_function(Token* tokens, int tok_count);
Node* make_list(Token* tokens, int tok_count);
Node* make_num(double number);
Node* make_identifier(char* name);
Node* make_str(char* str, int is_svets);
Node* make_binary(Node* left, TokType op, Node* right);
Node* parse_exp(Token* tokens, int tok_count);
Node* parse_factor(Token* tokens, int tok_count);
Node* parse_term(Token* tokens, int tok_count);
Node* parse_cmp(Token* tokens, int tok_count);
Node* parse_expression(Token* tokens, int tok_count);
Node* parse_cond_block(Token* tokens, int tok_count, TokType type, int debug_level);
Node* parse_band(Token* tokens, int tok_count);
Node* parse_output_statement(Token* tokens, int tok_count, TokType type);
Node* parse_statement(Token* tokens, int tok_count, int debug_level);
Node* parse_boul(Token* tokens, int tok_count, int debug_level);
Node** build_ast(Token* tokens, int tok_count, int* ast_size, int debug_level);
Token* tokenize(char* buff, int* tok_amount, int debug_level);

Node* evaluate(Node** ast, const Node* node, Scope* scope);
char* create_svets_string(char* str, Scope* scope);
void print_item(Node* item);
void foug(Node** ast, Node* node, Scope* scope);
void tpos_call(char* call, const int is_dill);
void tpos(Node** ast, Node* node, Scope* scope);
void create_variable(Node* value, char* name, Scope* scope);
void change_var_value(Scope* scope, char* name, Node* new_value, Node** indicies, int index_count);
UnnamedVariable get_var_value(Scope* scope, char* name);
void band(Node** ast, Node* node, Scope* scope);
void interpret_block(Node** ast, Node* block, Scope* scope);
void interpret_ast(Node** ast, int ast_size, Scope* main_scope);
void create_scope(void);
void call_function(Node** ast, const Node* node, Scope* scope);
void call_builtin(Node** ast, const Node* node, Scope* scope);
void interpret_function(Node** ast, const Node* node, Scope* scope, int i);
BultRet bult(char* file_name, int debug);
void bult_rec(char* file_name, BultFileTypes* visited_files, String* buff, int* origin_rows, int is_origin);
void throw_error(ErrorType type, char* message);

void stack_init(Stack* stack, int element_size, int capacity);
void stack_push(Stack* stack, void* value);
void stack_pop(Stack* stack, void* out);
void stack_peek(Stack* stack, void* out);

// builtins

void foglang_exit(Node** args, int argc);
void foglang_len(Node** args, int argc);

extern void (*builtins[])(Node**, int);
extern char* builtins_names[];
extern const int builtin_c;