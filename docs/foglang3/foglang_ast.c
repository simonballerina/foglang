#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "foglang.h"

int current = 0;

Node* make_num(double number){
    Node* ret = malloc(sizeof(Node));
    if (!ret) {
        printf("Memory allocation failed\n");
        exit(1);
    }
    ret->number.value = number;
    ret->type = NODE_NUMBER;
    return ret;
}

Node* make_identifier(char* name) {
    Node* ret = malloc(sizeof(Node));
    if (!ret) {
        printf("Memory allocation failed\n");
        exit(1);
    }
    
    ret->string.string = strdup(name);
    ret->type = NODE_IDENTIFIER;
    
    return ret;
}

Node* make_str(char* str, int is_svets) {
    Node* ret = malloc(sizeof(Node));
    if (!ret) {
        printf("Memory allocation failed for string\n");
        exit(1);
    }

    ret->string.string = strdup(str);
    ret->string.is_svets = is_svets;
    ret->type = NODE_STRING;

    return ret;
}

Node* make_binary(Node* left, TokType op, Node* right){
    Node* ret = malloc(sizeof(Node));
    if (!ret) {
        printf("Memory allocation failed for binary\n");
        exit(1);
    }
    ret->type = NODE_BINARY;

    ret->binary.left = left;
    ret->binary.right = right;
    ret->binary.op = op;

    return ret;
}

Node* make_function(Token* tokens, int tok_count) {
    Node* ret = malloc(sizeof(Node));
    if (!ret) goto malloc_error;
    ret->type = NODE_FUNCTION_CALL;
    ret->function.name = strdup(tokens[current].string.string);
    current+=2; // skip function name and left parenthesis

    // count amount of arguments
    int arg_count = 0;
    int depth = 0;
    int found_one_arg = 0;


    for (int i = current; i < tok_count; i++) {
        
        if (i == current && tokens[i].type != RIGHT_PAR) found_one_arg = 1;

        if (tokens[i].type == LEFT_PAR || tokens[i].type == LEFT_BRACKET) {
            depth++;
        }
        if (tokens[i].type == RIGHT_PAR) {
            if (depth == 0) break;
            depth--;
        } else if (tokens[i].type == RIGHT_BRACKET && depth > 0) {
            depth--;
        }
        if (depth == 0 && tokens[i].type == COMMA) {
            arg_count++;
        }
    }
    arg_count += found_one_arg;

    Node** args = malloc(sizeof(Node*)*(arg_count+1)); // +1 to null terminate
    if (!args) goto malloc_error;

    // parse arguments
    int w = 0;
    int start = current;
    while (start < tok_count && tokens[start].type != RIGHT_PAR) {
        int arg_len = 0;
        int arg_depth = 0;
        int end = start;

        for (; end < tok_count; end++) {
            TokType type = tokens[end].type;
            if (arg_depth == 0 && (type == COMMA || type == RIGHT_PAR)) break;
            if (type == LEFT_PAR || type == LEFT_BRACKET) {
                arg_depth++;
            } else if ((type == RIGHT_PAR || type == RIGHT_BRACKET) && arg_depth > 0) {
                arg_depth--;
            }
            arg_len++;
        }

        if (arg_len > 0) {
            int saved = current;
            current = 0;
            args[w++] = parse_cmp(tokens + start, arg_len);
            current = saved;
        }

        if (end >= tok_count || tokens[end].type == RIGHT_PAR) break;
        start = end + 1;
    }
    args[w] = NULL;

    int call_depth = 0;
    while (current < tok_count) {
        if (tokens[current].type == LEFT_PAR) {
            call_depth++;
        }
        else if (tokens[current].type == RIGHT_PAR) {
            if (call_depth == 0) break;
            call_depth--;
        }
        current++;
    }

    ret->function.arguments = args;

    return ret;

    malloc_error:
        printf("Memory allocation failed for function\n");
        exit(1);
}

Node* make_list(Token* tokens, int tok_count){
    int list_tok_len = 1; // first bracket doesn't count: +1
    // count amount if items in list
    int list_len = 1; // one more item than amount of commas
    int depth = 0;
    for (int i = current+1; i < tok_count; i++){ // begin inside list

        list_tok_len++;
        if (tokens[i].type == LEFT_BRACKET || tokens[i].type == LEFT_PAR) depth++;
        else if (tokens[i].type == RIGHT_BRACKET) {
            if (depth == 0) break;
            depth--;
        } else if (tokens[i].type == RIGHT_PAR && depth > 0) {
            depth--;
        }
        if (tokens[i].type == COMMA && depth == 0) list_len++;
    }
    if (list_tok_len == 2){ // empty list
        list_len--;
    }

    Node** list = malloc(sizeof(Node*)*(list_len)); 
    if (!list) goto malloc_error;
    
    int w = 0;
    // write list item to list
    for (int i = current+1; i < tok_count && w < list_len; i++){
        int item_len = 0;
        int depth = 0;
        for (int j = i; j < tok_count; j++) {
            if (tokens[j].type == LEFT_BRACKET || tokens[j].type == LEFT_PAR) depth++;
            else if (tokens[j].type == RIGHT_BRACKET) {
                if (depth == 0) break;
                depth--;
            } else if (tokens[j].type == RIGHT_PAR && depth > 0) depth--;
            if (depth == 0 && tokens[j].type == COMMA) break;
            item_len++;
        }
        int saved = current;
        current = 0;
        Node* item = parse_cmp(tokens+i, item_len);
        current = saved;
        list[w++] = item;

        i += item_len; 
    }

    Node* ret = malloc(sizeof(Node));
    if (!ret) goto malloc_error;
    ret->type = NODE_LIST;
    ret->list.list = list;
    ret->list.len = list_len;

    current += list_tok_len-1; // skip list tokens
    return ret;

    malloc_error:
        printf("Memory allocation failed\n");
        exit(1);
}

Node* parse_exp(Token* tokens, int tok_count) {
    if (tokens[current].type == NUMBER) {
        Node* ret = make_num(tokens[current].value);
        current++;

        return ret;
    }
    if (tokens[current].type == IDENTIFIER && tokens[current+1].type != LEFT_PAR) {
        Node* ret = make_identifier(tokens[current].string.string);
        current++;

        return ret;
    }
    if (tokens[current].type == IDENTIFIER && tokens[current+1].type == LEFT_PAR) {
        Node* ret = make_function(tokens, tok_count);
        current++;

        return ret;
    }
    if (tokens[current].type == STRING) {
        Node* ret = make_str(tokens[current].string.string, tokens[current].string.is_svets);
        current++;

        return ret;
    }
    if (tokens[current].type == LEFT_BRACKET) {

        Node* ret = make_list(tokens, tok_count);
        current++;
        
        return ret;

    }
    if (tokens[current].type == LEFT_PAR) {

        current++;

        Node* expr = parse_cmp(tokens, tok_count);

        if(tokens[current].type != RIGHT_PAR) {
            printf("Expected )\n");
            exit(1);
        }

        current++;

        return expr;
    }
    printf("Expected number, got ");
    print_tokens(tokens+current, 1);
    exit(1);

}

Node* parse_factor(Token* tokens, int tok_count) {
    if (current < tok_count && tokens[current].type == OP_SUB) {
        current++;
        return make_binary(make_num(0), OP_SUB, parse_factor(tokens, tok_count));
    }

    Node* left = parse_exp(tokens, tok_count);


    while (current < tok_count &&
        (tokens[current].type == OP_EXP))
    {
        TokType op = tokens[current].type;

        current++;

        Node* right = parse_exp(tokens, tok_count);

        left = make_binary(left, op, right);
    }

    return left;
}

Node* parse_term(Token* tokens, int tok_count){

    Node* left = parse_factor(tokens, tok_count);


    while (current < tok_count &&
        (tokens[current].type == OP_MUL ||
            tokens[current].type == OP_DIV ||
            tokens[current].type == OP_EXP ||
            tokens[current].type == OP_MOD) )
    {
        TokType op = tokens[current].type;

        current++;

        Node* right = parse_factor(tokens, tok_count);

        left = make_binary(left, op, right);
    }

    return left;
}

Node* parse_cmp(Token* tokens, int tok_count) {
    Node* left = parse_expression(tokens, tok_count);

    while (current < tok_count && (tokens[current].type == CMP_EQUALS || 
            tokens[current].type == CMP_NOT_EQUALS || 
            tokens[current].type == CMP_GREATER_THAN || 
            tokens[current].type == CMP_LESS_THAN)) 
    {
        TokType op = tokens[current].type;
        current++;

        Node* right = parse_expression(tokens, tok_count);

        left = make_binary(left, op, right);
    }

    return left;

}

Node* parse_expression(Token* tokens, int tok_count){

    Node* left = parse_term(tokens, tok_count);

    while (current < tok_count && 
        (tokens[current].type == OP_ADD || 
            tokens[current].type == OP_SUB)) 
    {
        TokType op = tokens[current].type;
        current++;

        Node* right = parse_term(tokens, tok_count);

        left = make_binary(left, op, right);

    }

    return left;

}

Node* parse_boul(Token* tokens, int tok_count, int debug_level) {
    current++; // skip BOUL

    Node* ret = malloc(sizeof(Node));
    if (!ret) goto malloc_error;

    // save function name
    ret->block.function_name = strdup(tokens[current].string.string);
    current++;

    // count amount of parameters
    int parameter_count = 0; // function name counts as a parameter, but shouldn't count as parameter
    for (int i = current; i < tok_count; i++) {
        if (tokens[i].type == OPEN_BLOCK) break;
        if (tokens[i].type == IDENTIFIER) parameter_count++;
    }

    char** parameters = malloc(sizeof(char*)*(parameter_count+1)); // +1 to null terminate
    if (!parameters) goto malloc_error;

    int w = 0;
    for (int i = current; i < tok_count; i++) {
        current++;
        if (tokens[i].type == OPEN_BLOCK) break;
        if (tokens[i].type == IDENTIFIER) {
            parameters[w++] = strdup(tokens[i].string.string);
        }
    }
    parameters[w] = 0; // null terminate


    // Count statement/block size
    int len = 0;
    int depth = 0;
    for (int i = current; i < tok_count; i++) {
        if (tokens[i].type == CLOSE_BLOCK) {
            if (depth == 0) break;
            depth--;
        } else if (tokens[i].type == OPEN_BLOCK) {
            if (depth == 0) len++;
            depth++;
        } else if (depth == 0 && tokens[i].type == TERMINATOR) {
            len++;
        }
    }

    Node** block = malloc(sizeof(Node*)*len);
    if (!block) goto malloc_error;

    int statement_count = 0;

    while (tokens[current].type != CLOSE_BLOCK && tokens[current].type != FILE_END) {
        block[statement_count++] = parse_statement(tokens, tok_count, debug_level);
    }
    current++; // skip }

    ret->type = NODE_BOUL;
    ret->block.parameters = parameters;
    ret->block.block = block;
    ret->block.statement_count = statement_count;

    return ret;

    malloc_error:
        printf("Memory allocation failed for function\n");
        exit(1);
}

Node* parse_cond_block(Token* tokens, int tok_count, TokType type, int debug_level) {
    Node* ret = malloc(sizeof(Node));
    if (!ret) goto malloc_error;

    Node* condition;
    if (type == ANNARS) {
        condition = calloc(1, sizeof(Node));
        if (!condition) goto malloc_error;
        condition->type = NODE_NULL;

        if (tokens[current].type == GIVET) {
            Node** block = malloc(sizeof(Node*));
            if (!block) goto malloc_error;

            block[0] = parse_statement(tokens, tok_count, debug_level);
            ret->type = NODE_ANNARS;
            ret->block.condition = condition;
            ret->block.block = block;
            ret->block.statement_count = 1;
            ret->block.annars = NULL;
            return ret;
        }
    } else {
        current++; // skip GIVET/NAER
        condition = parse_cmp(tokens, tok_count);
    }

    current++; // skip {

    // Count statement/block size
    int len = 0;
    int depth = 0;
    for (int i = current; i < tok_count; i++) {
        if (tokens[i].type == CLOSE_BLOCK) {
            if (depth == 0) break;
            depth--;
        } else if (tokens[i].type == OPEN_BLOCK) {
            if (depth == 0) len++;
            depth++;
        } else if (depth == 0 && tokens[i].type == TERMINATOR) {
            len++;
        }
    }    

    Node** block = malloc(sizeof(Node*)*len);
    if (!block) goto malloc_error;

    int statement_count = 0;

    while (tokens[current].type != CLOSE_BLOCK && tokens[current].type != FILE_END) {
        block[statement_count++] = parse_statement(tokens, tok_count, debug_level);
    }
    current++; // skip }
    if (tokens[current].type == ANNARS) {
        current++; // skip ANNARS
        ret->block.annars = parse_cond_block(tokens, tok_count, ANNARS, debug_level);
    } else {
        ret->block.annars = NULL;
    }

    NodeType ret_type = NODE_ANNARS;
    if (type == NAER) ret_type = NODE_NAER;
    else if (type == GIVET) ret_type = NODE_GIVET;
    ret->type = ret_type;
    ret->block.condition = condition;
    ret->block.block = block;
    ret->block.statement_count = statement_count;

    return ret;
    malloc_error:
        printf("Memory allocation failed for conditional block\n");
        exit(1);
}

Node* parse_band(Token* tokens, int tok_count) {
    current++;
    Node* ret = malloc(sizeof(Node));
    if (!ret) goto malloc_error;

    ret->band.indicies = NULL;
    ret->band.name = strdup(tokens[current++].string.string);
    ret->band.index_count = 0;

    Node* index_list = NULL;
    for(;;) {
        if (tokens[current].type == LEFT_BRACKET) {
            // treat like a list with one item
            index_list = make_list(tokens, tok_count);
            Node* index = clone_node(index_list->list.list[0]);
            free_node(index_list);
            current++; // skip ]
            ret->band.indicies = realloc(ret->band.indicies, sizeof(Node*) * (ret->band.index_count + 1));
            ret->band.indicies[ret->band.index_count++] = index;
        } else if (tokens[current].type == CMP_EQUALS) {
            current++;
            break;
        }
        else {
            // ERROR: syntax error, expected = or [ for band statement
        }
    }

   /* if (tokens[current].type == LEFT_BRACKET){
        // treat like a list with one item
        Node* index_list = make_list(tokens, tok_count);
        Node* index = clone_node(index_list->list.list[0]);
        free_node(index_list);
        current+=2;
        ret->band.index = index;
    } else if (tokens[current].type == CMP_EQUALS) current++;
    else {
        // ERROR: syntax error
    }*/
    Node* value = parse_cmp(tokens, tok_count);
    ret->band.value = value;
    ret->type = NODE_BAND;

    if (tokens[current].type != TERMINATOR){
        printf("Expected ;, got ");
        print_tokens(tokens+current, 1);
        exit(1);
    }

    current++;

    return ret;

    malloc_error:
        printf("Memory allocation failed for band statement\n");
        exit(1);
}

Node* parse_output_statement(Token* tokens, int tok_count, TokType type) {
    current++; // skip 'foug'/'tpos'

    Node* ret = malloc(sizeof(Node));
    if (!ret) goto malloc_error;

    int is_junk = 0;
    int is_svets = 0;

    while (tokens[current].type == SVETS || tokens[current].type == JUNK) {

        if (tokens[current].type == SVETS) is_svets = 1;
        if (tokens[current].type == JUNK) is_junk = 1;

        current++;
    }
    Node* eval_str = parse_expression(tokens, tok_count);
    
    if (type == FOUG) {
        ret->type = NODE_FOUG;

        ret->foug.is_junk = is_junk;
        ret->foug.is_svets = is_svets;

        ret->foug.string = eval_str;
    }
    
    else if (type == TPOS) {
        ret->type = NODE_TPOS;
        ret->tpos.is_svets = is_svets;

        ret->foug.string = eval_str;
    }

    current++;

    return ret;

    malloc_error:
        printf("Memory allocation failed\n");
        exit(1);
}

Node* parse_statement(Token* tokens, int tok_count, int debug_level) {

    if (debug_level > 2) printf("Parsing token with type: '%s'\n", tok_type_to_string(tokens[current].type));

    if (tokens[current].type == BAND)
        return parse_band(tokens, tok_count);

    if (tokens[current].type == GIVET)
        return parse_cond_block(tokens, tok_count, GIVET, debug_level);

    if (tokens[current].type == NAER)
        return parse_cond_block(tokens, tok_count, NAER, debug_level);

    if (tokens[current].type == FOUG)
        return parse_output_statement(tokens, tok_count, FOUG);

    if (tokens[current].type == TPOS)
        return parse_output_statement(tokens, tok_count, TPOS);

    if (tokens[current].type == BOUL)
        return parse_boul(tokens, tok_count, debug_level);

    if (tokens[current].type == RETURN) {

        current++; // skip RETURN

        Node* ret = malloc(sizeof(Node));
        if (!ret) goto malloc_error;

        ret->type = NODE_RETURN;
        if (tokens[current].type == TERMINATOR) {
            ret->ret.value = malloc(sizeof(Node));
            if (!ret->ret.value) goto malloc_error;
            ret->ret.value->type = NODE_NULL;
            current++; // skip ;
            return ret;
        }
        ret->ret.value = parse_cmp(tokens, tok_count);

        if (tokens[current].type != TERMINATOR) {
            printf("Expected ; after return, got ");
            print_tokens(tokens + current, 1);
            exit(1);
        }

        current++; // skip ;

        return ret;
    }


    if (tokens[current].type == IDENTIFIER || tokens[current].type == NUMBER || tokens[current].type == STRING || tokens[current].type == LEFT_PAR) {
        Node* ret = parse_cmp(tokens, tok_count);

        current++;

        return ret;
    }
    
    if (debug_level > 0) printf("Unknown token: '%s', type: '%d'\n", tokens[current].string.string, tokens[current].type);

    return NULL;

    malloc_error:
        printf("Memory allocation failed\n");
        exit(1);
}



Node** build_ast(Token* tokens, int tok_count, int* ast_size, int debug_level){
    if (debug_level > 0) printf("Building AST...\n");
    // Count semicolons and blocks
    int len = 0;
    for (int i = 0; i < tok_count; i++) {
        if (tokens[i].type == TERMINATOR || tokens[i].type == OPEN_BLOCK) len++;
    }

    Node** ast = malloc(sizeof(Node*)*(len+1));
    if (!ast) goto malloc_error;

    int ast_top = 0;

    while (tokens[current].type != FILE_END) {
        Node* statement = parse_statement(tokens, tok_count, debug_level);
        ast[ast_top++] = statement;
    }
    *ast_size = ast_top;
    ast[ast_top] = malloc(sizeof(Node));
    if (!ast[ast_top]) goto malloc_error;
    ast[ast_top]->type = FILE_END;

    if (debug_level > 0) printf("AST generation complete, %d nodes generated\n\n", ast_top);

    return ast;
    malloc_error:
        printf("Memory allocation failed\n");
        exit(1);

}


Token* tokenize(char* buff, int* tok_amount, int debug_level) {

    if (debug_level > 0) printf("Tokenizing...\n");

    Stack token_stack;
    stack_init(&token_stack, sizeof(Token), 64);

    int is_svets = 0;
    
    int buff_len = strlen(buff);
    for (int i = 0; i < buff_len; i++){

        char letter = buff[i];
        if (letter == ' ' || letter == '\n' || letter == '\t') continue;

        Token stack_top;
        stack_peek(&token_stack, &stack_top);
        if (debug_level > 2) {
            printf("%s ", tok_type_to_string(stack_top.type));
            for (int k = 0; *(buff+i+k-5) != '\n'; k++) {
                printf("%c", *(buff+i+k-5));
            }
            printf("\n");
        }



        int is_negative_number =
            letter == '-' &&
            i+1 < buff_len &&
            isdigit(buff[i+1]) &&
            (token_stack.top == 0 ||
                (stack_top.type != NUMBER &&
                    stack_top.type != STRING &&
                    stack_top.type != IDENTIFIER &&
                    stack_top.type != RIGHT_PAR &&
                    stack_top.type != RIGHT_BRACKET));
        if (isdigit(letter) || is_negative_number){
            // find how many chars the number is
            int number_start = i + is_negative_number;
            int len = 0;
            while (number_start+len < buff_len &&
                (isdigit(buff[number_start+len]) || buff[number_start+len] == '.')) len++;

            double v = 0;
            sscanf(buff+number_start, "%lf", &v);
            if (is_negative_number) v *= -1;

            Token tok = {
                .type = NUMBER,
                .value = v
            };
            stack_push(&token_stack, &tok);

            i += number_start-i+len-1;
            continue;
        }
        Token tok;
        switch (letter) {
            case '(':
                tok.type = LEFT_PAR;
                stack_push(&token_stack, &tok);
                continue;

            case ')':
                tok.type = RIGHT_PAR;
                stack_push(&token_stack, &tok);
                continue;

            case ',':
                tok.type = COMMA;
                stack_push(&token_stack, &tok);
                continue;

            case '+':
                tok.type = OP_ADD;
                stack_push(&token_stack, &tok);
                continue;

            case '-':
                tok.type = OP_SUB;
                stack_push(&token_stack, &tok);
                continue;

            case '*':
                tok.type = OP_MUL;
                stack_push(&token_stack, &tok);
                continue;

            case '/':
                tok.type = OP_DIV;
                stack_push(&token_stack, &tok);
                continue;

            case '%':
                tok.type = OP_MOD;
                stack_push(&token_stack, &tok);
                continue;

            case '^':
                tok.type = OP_EXP;
                stack_push(&token_stack, &tok);
                continue;

            case '=':
                tok.type = CMP_EQUALS;
                stack_push(&token_stack, &tok);
                continue;

            case '>':
                tok.type = CMP_GREATER_THAN;
                stack_push(&token_stack, &tok);
                continue;

            case '<':
                tok.type = CMP_LESS_THAN;
                stack_push(&token_stack, &tok);
                continue;

            case ';':
                tok.type = TERMINATOR;
                stack_push(&token_stack, &tok);
                continue;

            case '{':
                tok.type = OPEN_BLOCK;
                stack_push(&token_stack, &tok);
                continue;
            case '}':
                tok.type = CLOSE_BLOCK;
                stack_push(&token_stack, &tok);
                continue;

            case '[':
                tok.type = LEFT_BRACKET;
                stack_push(&token_stack, &tok);
                continue;
            case ']':
                tok.type = RIGHT_BRACKET;
                stack_push(&token_stack, &tok);
                continue;

            case '"': { // Create string
                tok.type = STRING;
                if (is_svets) {
                    tok.string.is_svets = 1;
                    is_svets = 0;
                }
                // Get str len
                int len = 0;
                int depth = 0;

                for (int j = 1+i; j < buff_len; j++){
                    if (buff[j] == '%' && !depth) {depth = 1;}
                    else if (buff[j] == '%' && depth) {depth = 0;}
                    
                    if (depth == 0 && buff[j] == '"') {break;}

                    len++;
                }
                
                char* string = malloc(len+1);

                if (!string) goto malloc_error;

                int w = 0;
                char* tmp = buff+1+i;
                for (int j = 0; j < len; j++) {
                    if (tmp[j] == '\\' && j+1 < len && tmp[j+1] == 'n') {
                        string[w++] = '\n';
                        j++;
                    } else {
                        string[w++] = tmp[j];
                    }
                }
                string[w] = '\0';

                tok.string.string = string;
                stack_push(&token_stack, &tok);
                i+=len+1;
                continue;
            }
        }
        if (strncmp(buff+i, "band ", 5) == 0){
            tok.type = BAND;
            stack_push(&token_stack, &tok);
            i += 4;
            continue;
        } else if (strncmp(buff+i, "foug ", 5) == 0){
            tok.type = FOUG;
            stack_push(&token_stack, &tok);
            i += 4;
            continue;
        } else if (strncmp(buff+i, "tpos ", 5) == 0){
            tok.type = TPOS;
            stack_push(&token_stack, &tok);
            i += 4;
            continue;
        } else if (strncmp(buff+i, "naer ", 5) == 0){
            tok.type = NAER;
            stack_push(&token_stack, &tok);
            i += 4;
            continue;
        } else if (strncmp(buff+i, "svets", 5) == 0){
            is_svets = 1;
            i += 4;
            continue;
        } else if (strncmp(buff+i, "junk ", 5) == 0){
            tok.type = JUNK;
            stack_push(&token_stack, &tok);
            i += 4;
            continue;
        } else if (strncmp(buff+i, "boul ", 5) == 0){
            tok.type = BOUL;
            stack_push(&token_stack, &tok);
            i += 4;
            continue;
        } else if (strncmp(buff+i, "givet att ", 10) == 0) {
            tok.type = GIVET;
            stack_push(&token_stack, &tok);
            i += 9;
            continue;
        } else if (strncmp(buff+i, "return", 6) == 0) {
            tok.type = RETURN;
            stack_push(&token_stack, &tok);
            i += 5;
            continue;
        } else if (strncmp(buff+i, "annars", 6) == 0) {
            tok.type = ANNARS;
            stack_push(&token_stack, &tok);
            i += 5;
            continue;
        } else if (strncmp(buff+i, "om", 2) == 0) {
            tok.type = GIVET;
            stack_push(&token_stack, &tok);
            i += 1;
            continue;
        }else if (strncmp(buff+i, "!=", 2) == 0) {
            tok.type = CMP_NOT_EQUALS;
            stack_push(&token_stack, &tok);
            i += 1;
            continue;
        } else {
            // anta identifier
            int j = i;
            while (j < buff_len && ((buff[j] >= 'a' && buff[j] <= 'z') || (buff[j] >= 'A' && buff[j] <= 'Z') || (buff[j] >= '0' && buff[j] <= '9') || buff[j] == '_')) j++;
            j -= i;
            tok.type = IDENTIFIER;
            tok.string.string = malloc(j+1);
            if (!tok.string.string) goto malloc_error;
            strncpy(tok.string.string, buff+i, j);
            tok.string.string[j] = '\0';
            
            stack_push(&token_stack, &tok);
            i+=j-1;
        }
        
    }

    Token tok = {
        .type = FILE_END
    };
    stack_push(&token_stack, &tok);

    *tok_amount = token_stack.top - 1;
    if (debug_level > 0) printf("Tokenization complete, %d tokens generated\n", token_stack.top);
    return (Token*)(token_stack.data);

    malloc_error:
        printf("Memory allocation failed\n");
        exit(1);
}

/*
    Mathematical evaluator
*/

/*double interpret(Node* ast) {

    if (ast->type == NODE_NUMBER) return ast->number.value;

    // bin expr
    double left = interpret(ast->binary.left);
    double right = interpret(ast->binary.right);

    switch (ast->binary.op) {
        case OP_ADD:
            return left + right;
            break;
        case OP_DIV:
            return left / right;
            break;
        case OP_MOD:
            return (int)left % (int)right;
            break;
        case OP_MUL:
            return left * right;
            break;
        case OP_SUB:
            return left - right;
            break;
        case CMP_EQUALS:
            return left == right;
            break;
    }
}*/
