

#include "foglang.h"

#include "utils.c"
#include "debug.c"
#include "ast.c"
#include "stack.c"
#include "var.c"
#include "builtins.c"


Stack scopes;
Stack return_values;
Stack return_pc;
Stack func_names;
Stack func_pc;

void (*builtins[])(Node**, int) = {foglang_exit, foglang_len};
char* builtins_names[] = {"exit", "len"};
const int builtin_c = sizeof(builtins)/sizeof(builtins[0]);



#ifndef PATH_MAX
    #define PATH_MAX 1024
#endif

#ifndef LIBPATH
    #ifdef __APPLE__
        #define LIBPATH "/usr/local/lib/foglang3/"
    #endif

    #ifdef _WIN32
        #define LIBPATH "C:\\Program Files\\foglang3\\lib\\"
    #endif

    #ifdef __linux__
        #define LIBPATH "/usr/local/lib/foglang3/"
    #endif
#endif

#ifndef PACKPATH
    #ifdef __APPLE__
        #define PACKPATH "~/Library/Application Support/foglang3/packages/"
    #endif

    #ifdef _WIN32
        #define PACKPATH "C:\\Program Files\\foglang3\\packages\\"
    #endif

    #ifdef __linux__
        #define PACKPATH "~/.local/share/foglang3/packages/"
    #endif
#endif


void bult_rec(char* file_name, BultFileTypes* visited_files, String* buff, int* origin_rows, int is_origin) {

    #ifdef _WIN32 
        const char slash = '\\';
    #else
        const char slash = '/';
    #endif

    // save origin wd
    char start_wd[PATH_MAX];
    getcwd(start_wd, PATH_MAX);

    int file_name_len = strlen(file_name);

    char* text = read_file(file_name); 
    
    if (!text) {
        char msg[256]; 

        snprintf(msg, sizeof(msg), "Failed to read file '%s'", file_name);

        throw_error(ERR_FILE, msg);
    }


    // cd to the directory of the file
    for (int i = file_name_len-1; i >= 0; i--) {

        if (file_name[i] == slash) {
            char* file_path = malloc(i+1);
            if (!file_path) throw_error(ERR_MALLOC, NULL);

            memcpy(file_path, file_name, i);
            file_path[i] = '\0';
            chdir(file_path);

            free(file_path);
            break;
        }
    }


    int text_len = strlen(text);

    // count origin file rows
    if (is_origin) {
        for (int i = 0; i < text_len; i++) {
            if (text[i] == '\n') (*origin_rows)++;
        }
    }


    for (int i = 0; i < text_len; i++) {


        if (i+5 < text_len && !strncmp(text+i, "bult ", 5)) {
            
            i+=5;
            // find if it's sax or gung
            int is_sax = 0, is_gung = 0;

            if (i+4 < text_len && !strncmp(text+i, "sax ", 4)) {
                is_sax = 1;
                i+=4;
            } else if (i+5 < text_len && !strncmp(text+i, "gung ", 5)) {
                is_gung = 1;
                i+=5;
            }

            char*** v;
            int* cap;
            int* top;

            if (is_sax) {
                v = &visited_files->sax.arr;
                cap = &visited_files->sax.cap;
                top = &visited_files->sax.top;
            } else if (is_gung) {
                v = &visited_files->gung.arr;
                cap = &visited_files->gung.cap;
                top = &visited_files->gung.top;
            } else {
                v = &visited_files->lib.arr;
                cap = &visited_files->lib.cap;
                top = &visited_files->lib.top;
            }


            // find importname
            int pack_len = 0;
            for (int j = i; j < text_len; j++) {
                if (text[j] == ';') break;
                pack_len++;
            }

            // copy name
            char* pack_name = malloc(pack_len+1); // free later!!
            if (!pack_name) throw_error(ERR_MALLOC, NULL);
            memcpy(pack_name, text+i, pack_len);
            pack_name[pack_len] = '\0';

            
            int cont = 0;
            for (int j = 0; j < *top; j++) { // check if file already is in importlist
                if (!strcmp(pack_name, (*v)[j])) {
                    cont = 1;
                }
            }
            if (cont) continue;

            // add to list
            if (*top >= *cap) {
                char** new = realloc(*v, ((*cap)*2)*sizeof(char*));
                if (!new) throw_error(ERR_MALLOC, NULL);

                *cap *= 2;
                *v = new;
            }

            // if sax, add to getcwd

            char wd[PATH_MAX];
            getcwd(wd, PATH_MAX);

            if (is_sax && pack_name[0] != slash) { // absolute paths dont need getcwd
                // add getcwd to name
                int wd_len = strlen(wd);

                char* new_name = malloc(wd_len + pack_len + 2);
                if (!new_name) throw_error(ERR_MALLOC, NULL);

                memcpy(new_name, wd, wd_len);
                new_name[wd_len] = slash;
                memcpy(new_name + wd_len + 1, pack_name, pack_len);
                new_name[wd_len + 1 + pack_len] = '\0';
                
                free(pack_name);
                pack_name = new_name;
            } else if (is_gung){
                char* prefix = PACKPATH;

                // getenv("HOME") + prefix + pack_name + /main.fg
                char* home = getenv("HOME");
                if (!home) {
                    throw_error(-1, "Error\nCould not get the HOME environment variable");                    
                }

                int home_len = strlen(home);
                int prefix_len = strlen(prefix);
                int pack_len = strlen(pack_name);
                int new_name_len = home_len + prefix_len-1 + pack_len + 8; // 8 for "/main.fg"
                char* new_name = malloc(new_name_len + 1);
                if (!new_name) throw_error(ERR_MALLOC, NULL);
                
                memcpy(new_name, home, home_len);
                memcpy(new_name+home_len, prefix+1, prefix_len-1); // +1 and -1 to remove the ~ from prefix
                memcpy(new_name+home_len+prefix_len-1, pack_name, pack_len);
                memcpy(new_name+home_len+prefix_len-1+pack_len, "/main.fg", 8);

                new_name[new_name_len] = '\0';

                free(pack_name);
                pack_name = new_name;
                
            } else if (!is_sax && !is_gung) {
                char* prefix = LIBPATH;

                // prefix + pack_name + /main.fg
                int prefix_len = strlen(prefix);
                int pack_len = strlen(pack_name);
                int new_name_len = prefix_len + pack_len + 8; // 8 for "/main.fg"
                char* new_name = malloc(new_name_len + 1);
                if (!new_name) throw_error(ERR_MALLOC, NULL);
                
                memcpy(new_name, prefix, prefix_len); // +1 and -1 to remove the ~ from prefix
                memcpy(new_name+prefix_len, pack_name, pack_len);
                memcpy(new_name+prefix_len+pack_len, "/main.fg", 8);

                new_name[new_name_len] = '\0';

                free(pack_name);
                pack_name = new_name;
            }

            (*v)[*top] = pack_name;
            (*top)++;

            
            bult_rec(pack_name, visited_files, buff, origin_rows, 0);

        }
    }

    // add file content to buff
    // find program start excluding imports
    char* cleaned_text = text;
    int new_text_len = text_len;

    for (int i = 0; i < text_len; i++){
        if (i+5 < text_len && !strncmp(text+i, "bult ", 5)) {
            while (text[i] != ';') i++;
            cleaned_text = text+i+1+(i+1 < text_len && text[i+1] == '\n'); // +1 removes ;     +2 removes ; and \n
        }
    }
    new_text_len = text_len-(cleaned_text-text);

    // allocate och copy
    if (!(buff->string)) { // first time
        buff->string = malloc(new_text_len+1);
        if (!(buff->string)) throw_error(ERR_MALLOC, NULL);
        buff->len = new_text_len;
        
        memcpy(buff->string, cleaned_text, new_text_len);
        buff->string[new_text_len] = '\0';

    } else {

        char *tmp = realloc(buff->string, buff->len+new_text_len+2);
        if (!tmp)
            throw_error(ERR_MALLOC, NULL);
        buff->string = tmp;
        
        int old_len = buff->len;
        memcpy(buff->string+buff->len+1, cleaned_text, new_text_len);
        buff->string[buff->len] = '\n';
        buff->len = buff->len+new_text_len+1;
        buff->string[buff->len] = '\0';
        
    }


    free(text);

    chdir(start_wd);

    return;

}


BultRet bult(char* file_name, int debug){

    char start_wd[PATH_MAX];
    getcwd(start_wd, PATH_MAX);

    const int visited_capacity = 8;

    BultFileTypes visited_files = {

        .sax.arr = malloc(visited_capacity*sizeof(char*)), // realloc if needed
        .gung.arr = malloc(visited_capacity*sizeof(char*)), 
        .lib.arr = malloc(visited_capacity*sizeof(char*)),

        .sax.cap = visited_capacity,
        .gung.cap = visited_capacity,
        .lib.cap = visited_capacity,

        .sax.top = 0,
        .gung.top = 0,
        .lib.top = 0
    };

    String buff = {
        .len = 0,
        .string = 0
    };

    int origin_rows = 0;

    bult_rec(file_name, &visited_files, &buff, &origin_rows, 1);

    int final_rows = 0;
    for (int i = 0; i < buff.len; i++) {
        if (buff.string[i] == '\n') final_rows++;
    }

    int offset = final_rows - origin_rows;

    if (debug) {
        printf("\nvisited:\nsax:");
        for (int q = 0; q < visited_files.sax.top; q++){
            printf("    %s", (visited_files.sax.arr)[q]);
        }
        printf("\ngung:");
        for (int q = 0; q < visited_files.gung.top; q++){
            printf("    %s", (visited_files.gung.arr)[q]);
        }
        printf("\nlib:");
        for (int q = 0; q < visited_files.lib.top; q++){
            printf("    %s", (visited_files.lib.arr)[q]);
        }
        printf("\n\n");

    }
    for (int i = 0; i < visited_files.sax.top; i++){
        free(visited_files.sax.arr[i]);
    }
    for (int i = 0; i < visited_files.gung.top; i++){
        free(visited_files.gung.arr[i]);
    }
    for (int i = 0; i < visited_files.lib.top; i++){
        free(visited_files.lib.arr[i]);
    }
    free(visited_files.sax.arr);
    free(visited_files.gung.arr);
    free(visited_files.lib.arr);

    chdir(start_wd);

    return (BultRet){.buff = (String){.string = buff.string, .len = buff.len}, .import_line_count = offset};
}


void call_builtin(Node** ast, const Node* node, Scope* scope){

    int argument_count = 0;
    while (node->function.arguments[argument_count] != NULL) {
        argument_count++;
    }

    Node** args = malloc(argument_count*sizeof(Node*));
    for (int j = 0; j < argument_count; j++) {
        args[j] = evaluate(ast, node->function.arguments[j], scope);
    }


    for (int i = 0; i < builtin_c; i++){
        if (!strcmp(node->function.name, builtins_names[i])){
            builtins[i](args, argument_count);
        }
    }



    for (int i = 0; i < argument_count; i++){
        free(args[i]);
    }
    free(args);
}

void interpret_function(Node** ast, const Node* node, Scope* scope, int i){
    Scope function_scope = {
        .capacity = 8,
        .top = 0,
        .variables = malloc(8 * sizeof(Variable))
    };
    if (!function_scope.variables) {
        throw_error(ERR_MALLOC, NULL);
    }
    Scope* func_scope = &function_scope;

    int parameter_count = 0;
    while (ast[i]->block.parameters[parameter_count] != NULL) {
        parameter_count++;
    }

    int argument_count = 0;
    while (node->function.arguments[argument_count] != NULL) {
        argument_count++;
    }

    if (argument_count != parameter_count) {
        char msg[256];
        
        snprintf(msg, sizeof(msg), "Function '%s' expects %d arguments, got %d", node->function.name, parameter_count, argument_count);

        free_scope(func_scope);
        throw_error(ERR_TYPE, msg);
    }


    // assign arguments to parameters
    for (int j = 0; j < argument_count; j++) {
        Node* arg = evaluate(ast, node->function.arguments[j], scope);
        create_variable(arg, ast[i]->block.parameters[j], func_scope);
        free(arg);
    }

    int return_value_depth = return_values.top;
    for (int j = 0; j < ast[i]->block.statement_count; j++) {
        interpret_block(ast, ast[i]->block.block[j], func_scope);
        if (return_values.top > return_value_depth) {
            break;
        }
    }

    free_scope(func_scope);
    return;

}


void call_function(Node** ast, const Node* node, Scope* scope) {
    // push return program counter
    int ret_pc = current;
    stack_push(&return_pc, &ret_pc);
    

    // find function by searching func_names for called function name 
    for (int i = 0; i < func_names.top; i++) {
        if (!strcmp(((char**)func_names.data)[i], node->function.name)) {
            interpret_function(ast, node, scope, ((int*)(func_pc.data))[i]);
            return;
        }
    }

    call_builtin(ast, node, scope);
}


Node* evaluate(Node** ast, const Node* node, Scope* scope) { // returns node on the heap, free after use!
    
    Node* eval_node = clone_node(node); // copy node type to avoid changing the original node

    NodeType type = node->type;

    if (type == NODE_IDENTIFIER) {
        UnnamedVariable v = get_var_value(scope, node->string.string);
        if (v.type == TERMINATOR) {
            char msg[256];

            snprintf(msg, sizeof(msg), "Variable '%s' not found", node->string.string);

            print_scope(scope);
            throw_error(ERR_NAME, msg);
        }
        eval_node->type = v.type;
        type = v.type;
        free(eval_node->string.string);
        eval_node->string.string = NULL;
        if (v.type == NODE_NUMBER) eval_node->number.value = v.number;
        else if (v.type == NODE_STRING) {
            eval_node->string.string = strdup(v.string.string);
            eval_node->string.is_svets = v.string.is_svets;
        }
        else if (v.type == NODE_LIST) {
            eval_node->list.len = v.list.len;
            eval_node->list.list = malloc(v.list.len * sizeof(Node*));
            if (!eval_node->list.list) {
                throw_error(ERR_MALLOC, NULL);
            }
            for (int i = 0; i < v.list.len; i++) {
                eval_node->list.list[i] = clone_node(v.list.list[i]);
            }
        }

    }

    if (type == NODE_FUNCTION_CALL) {
        call_function(ast, node, scope);

        // pop return value from stack
        Node* ret_val = NULL;
        stack_pop(&return_values, &ret_val);
        free_node(eval_node);
        if (!ret_val) {
            exit(1);
        }
        return ret_val;
    }

    if (type == NODE_NUMBER || type == NODE_STRING || type == NODE_LIST || type == NODE_NULL) {
        if (type == NODE_STRING && eval_node->string.is_svets) {
            char* s_s = create_svets_string(eval_node->string.string, scope);
            free(eval_node->string.string);
            eval_node->string.string = s_s;
            eval_node->string.is_svets = 0;
        } else if (type == NODE_LIST) {
            for (int i = 0; i < eval_node->list.len; i++) {
                Node* item = eval_node->list.list[i];
                Node* evaluated_item = evaluate(ast, item, scope);
                free_node(item);
                eval_node->list.list[i] = evaluated_item;
            }
        }
        return eval_node;
    }
    // bin expr
    Node* left = evaluate(ast, eval_node->binary.left, scope);
    Node* right = evaluate(ast, eval_node->binary.right, scope);
    NodeType l_eval_type = left->type;
    NodeType r_eval_type = right->type;

    Node* ret;

    switch (node->binary.op) {

        case OP_ADD:
            
            if (l_eval_type == NODE_NUMBER && r_eval_type == NODE_NUMBER) {
                ret = make_num(left->number.value+right->number.value);
            } else if (l_eval_type == NODE_STRING && r_eval_type == NODE_STRING) {
                int l_len = strlen(left->string.string);
                int r_len = strlen(right->string.string);

                char* summed_str = malloc(l_len+r_len+1);
                if (!summed_str) throw_error(ERR_MALLOC, NULL);
                
                memcpy(summed_str, left->string.string, l_len);
                memcpy(summed_str+l_len, right->string.string, r_len);
                summed_str[l_len+r_len] = '\0';

                ret = make_str(summed_str, left->string.is_svets || right->string.is_svets);

                if (ret->string.is_svets) {
                    char* s_s = create_svets_string(ret->string.string, scope);
                    free(ret->string.string);
                    ret->string.string = s_s;
                    ret->string.is_svets = 0;
                }
            } else if (l_eval_type == NODE_LIST && r_eval_type == NODE_LIST) {
                Node** new_list = malloc((left->list.len + right->list.len) * sizeof(Node*));
                if (!new_list) throw_error(ERR_MALLOC, NULL);
                for (int i = 0; i < left->list.len; i++) {
                    new_list[i] = clone_node(left->list.list[i]);
                }
                for (int i = 0; i < right->list.len; i++) {
                    new_list[left->list.len + i] = clone_node(right->list.list[i]);
                }
                ret = malloc(sizeof(Node));
                if (!ret) throw_error(ERR_MALLOC, NULL);
                ret->type = NODE_LIST;
                ret->list.list = new_list;
                ret->list.len = left->list.len + right->list.len;
            } else {
                // ERROR: cannot add different data types
            }
            goto free_and_return;
            break;
        

        case OP_DIV:
            if (right->number.value == 0) {
                // ERROR: division by zero
            }
            if (l_eval_type != NODE_NUMBER || r_eval_type != NODE_NUMBER) {
                // ERROR: cannot divide non-numbers
            }
            ret = make_num(left->number.value/right->number.value);
            goto free_and_return;
            break;
        case OP_MOD:
            if (right->number.value == 0) {
                // ERROR: division by zero
            }
            if (l_eval_type != NODE_NUMBER || r_eval_type != NODE_NUMBER) {
                // ERROR: cannot divide non-numbers
            }
            ret = make_num((int)(left->number.value)%(int)(right->number.value));
            goto free_and_return;
            break;
        case OP_MUL:
            if (l_eval_type == NODE_STRING && r_eval_type == NODE_STRING) {
                // ERROR: cannot multiply strings
            } else if (l_eval_type == NODE_LIST || r_eval_type == NODE_LIST){
                // ERROR: cannot multiply lists
            }
            else if (l_eval_type == NODE_NUMBER && r_eval_type == NODE_NUMBER) {
                ret = make_num(left->number.value*right->number.value);
            } else if 
                ((l_eval_type == NODE_NUMBER && r_eval_type == NODE_STRING) || 
                (r_eval_type == NODE_NUMBER && l_eval_type == NODE_STRING)) {
                // multiply str with number
            }
            goto free_and_return;
            break;
        case OP_SUB:
            if (l_eval_type != NODE_NUMBER || r_eval_type != NODE_NUMBER) {
                // ERROR: cannot subtract non-numbers
            }
            ret = make_num(left->number.value-right->number.value);
            goto free_and_return;
            break;
        case OP_EXP:
            if (l_eval_type != NODE_NUMBER || r_eval_type != NODE_NUMBER) {
                // ERROR: cannot exponentiate non-numbers
            }
            ret = make_num(pow(left->number.value, right->number.value));
            goto free_and_return;
            break;
        case CMP_EQUALS:
            if (!(l_eval_type == r_eval_type)){
                // ERROR: cannot compare different data types
            }
            if (l_eval_type == NODE_NUMBER) {
                ret = make_num(left->number.value == right->number.value);
                goto free_and_return;
            } else if (l_eval_type == NODE_LIST) {
                ret = make_num(compare_lists(left, right));
                goto free_and_return;
            }
            ret = make_num(!strcmp(left->string.string, right->string.string));
            if (ret->string.is_svets) {
                char* s_s = create_svets_string(ret->string.string, scope);
                free(ret->string.string);
                ret->string.string = s_s;
                ret->string.is_svets = 0;
            }
            goto free_and_return;   
            break;
            
        case CMP_NOT_EQUALS:
            if (!(l_eval_type == r_eval_type)){
                // ERROR: cannot compare different data types
            }
            if (l_eval_type == NODE_NUMBER) {
                ret = make_num(left->number.value != right->number.value);
                goto free_and_return;   
            }

            ret = make_num(strcmp(left->string.string, right->string.string));

            if (ret->string.is_svets) {
                char* s_s = create_svets_string(ret->string.string, scope);
                free(ret->string.string);
                ret->string.string = s_s;
                ret->string.is_svets = 0;
            }
            goto free_and_return;
            break;
        case CMP_GREATER_THAN:
            if (l_eval_type != NODE_NUMBER || r_eval_type != NODE_NUMBER) {
                // ERROR: cannot compare value of non-numbers
            }
            if (l_eval_type == NODE_NUMBER) {
                ret = make_num(left->number.value > right->number.value);
                goto free_and_return;
            }
            break;
        case CMP_LESS_THAN:
            if (l_eval_type != NODE_NUMBER || r_eval_type != NODE_NUMBER) {
                // ERROR: cannot compare value of non-numbers
            }
            if (l_eval_type == NODE_NUMBER) {
                ret = make_num(left->number.value < right->number.value);
                goto free_and_return;
            }
            break;

        free_and_return:
            free_node(left);
            free_node(right);
            free_node(eval_node);
            return ret;
    }
    return NULL;


}



char* create_svets_string(char* str, Scope* scope) {

    int base_len = strlen(str);
    char* new_str = malloc(base_len + 1);
    if (!new_str) {
        throw_error(ERR_MALLOC, NULL);
    }

    int w = 0;
    for (int i = 0; i < base_len; i++){
        if (str[i] == '\\') {
            i++;
            continue;
        }
        if (str[i] == '%') {
            // find len of expression
            int svets_len = 0;
            int depth = 0;
            for (int j = i+1; j < base_len; j++){
                if (str[j] == '\\') {
                    j++; 
                    continue;
                }
                if (str[j] == '"' && !depth) depth = 1;
                else if (str[j] == '"' && depth) depth = 0;
                if (!depth && str[j] == '%') {
                    i++; 
                    break;
                }
                svets_len++;


            }
            if (svets_len <= 0) continue;

            // copy svets string and tokenize + build ast
            char* svets_part = malloc(svets_len+1);
            if (!svets_part) {
                throw_error(ERR_MALLOC, NULL);
            }
            memcpy(svets_part, str+i, svets_len);
            svets_part[svets_len] = '\0';

            int tok_amount = 0;
            Token* svets_tokens = tokenize(svets_part, &tok_amount, 0);
            int saved = current;
            current = 0;
            Node* svets_ast = parse_statement(svets_tokens, tok_amount, 0);
            current = saved;

            Node* complete_svets_string = evaluate(0, svets_ast, scope);

            // append complete_svets_string to new_str
            if (complete_svets_string->type == NODE_STRING) {
                int complete_svets_string_len = strlen(complete_svets_string->string.string);
                new_str = realloc(new_str, w + complete_svets_string_len + 1);
                if (!new_str) {
                    throw_error(ERR_MALLOC, NULL);
                }
                memcpy(new_str + w, complete_svets_string->string.string, complete_svets_string_len);
                w += complete_svets_string_len;
            } else if (complete_svets_string->type == NODE_NUMBER) {
                char num_str[32];
                snprintf(num_str, sizeof(num_str), "%g", complete_svets_string->number.value);
                int num_str_len = strlen(num_str);
                new_str = realloc(new_str, w + num_str_len + 1);
                if (!new_str) {
                    throw_error(ERR_MALLOC, NULL);
                }
                memcpy(new_str + w, num_str, num_str_len);
                w += num_str_len;
            }


            free_node(svets_ast);
            // free tokenized strings
            for (int k = 0; k < tok_amount; k++){
                if (svets_tokens[k].type == STRING) {
                    free(svets_tokens[k].string.string);
                }
            }
            free(svets_tokens);


            i+=svets_len+1;
        }
        new_str[w++] = str[i];
    }

    new_str[w] = '\0';
    
    return new_str;
}



void throw_error(ErrorType err, char* message){

    switch (err) {
        case ERR_MALLOC:
            print_red("Memory allocation error\n", 0);
            break;
        case ERR_TYPE:
            print_red("Type error\n", 0);
            break;  
        case ERR_MATH:
            print_red("Math error\n", 0);
            break;
        case ERR_INDEX:
            print_red("Index error\n", 0);
            break;
        case ERR_NAME:
            print_red("Name error\n", 0);
            break;
        case ERR_FILE:
            print_red("File error\n", 0);
            break;
    }
    if (message) print_red(message, 1);

    exit(err);

}



void print_item(Node* item){
    switch (item->type) {
        case NODE_NUMBER:
            if (item->number.value == (int)item->number.value) {
                printf("%d", (int)item->number.value);
            } else {
                printf("%lf", item->number.value);
            }
            break;
        case NODE_STRING:
            printf("%s", item->string.string);
            break;
        case NODE_LIST:
            printf("[");
            for (int i = 0; i < item->list.len; i++) {
                print_item(item->list.list[i]);
                if (i < item->list.len - 1) printf(", ");
            }
            printf("]");
            break;
        default:
            printf("(item at %p)", (void*)item);
    }
}

void tpos_call(char* call, const int is_dill){
    // create string in execvp form
    // count arguments
    #ifndef _WIN32

    int len = strlen(call);
    int arg_amount = 0;
    for (int i = 0; i < len; i++){
        if (call[i] == ' ') arg_amount++;
        while (call[i] == ' ') i++;
    }

    size_t size = (arg_amount+2)*sizeof(char*);
    char** args = malloc(size);
    if (!args) throw_error(ERR_MALLOC, NULL); 

    int argc = 0;

    char *token = strtok(call, " ");
    while (token) {
        args[argc++] = token;
        token = strtok(NULL, " ");
        }
    args[argc] = NULL;
    
    int id = fork();

    if (id == 0){

        int code = execvp(args[0], args);
        if (code == -1){
            if (*args[0] != '\0'){
                print_red("TPOS: Unknown command\n", 0);
            }
        }
    } else if (is_dill){
        wait(NULL);
    }

    free(args);

    #else // windows 

    STARTUPINFO si = {0};
    PROCESS_INFORMATION pi = {0};

    si.cb = sizeof(si);

    if (CreateProcess(
        NULL,
        call,
        NULL, NULL,
        FALSE,
        0,
        NULL,
        NULL,
        &si,
        &pi)){
        
        if (is_dill) {
            WaitForSingleObject(pi.hProcess, INFINITE);
            DWORD code;
            GetExitCodeProcess(pi.hProcess, &code);
            if (code != 0)
                print_red("TPOS: Process failed\n", 0);
        }
            
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        
    } else 
        print_red("TPOS: Unknown command\n", 0);
    

    #endif

    return;

}

void tpos(Node** ast, Node* node, Scope* scope) {
    Node* str = evaluate(ast, node->foug.string, scope);

    tpos_call(str->string.string, 1);

    free_node(str);
}

void foug(Node** ast, Node* node, Scope* scope){
    Node* str = evaluate(ast, node->foug.string, scope);

    print_item(str);
    printf("\n");

    free_node(str);
}



void band(Node** ast, Node* node, Scope* scope){
    Node* value = evaluate(ast, node->band.value, scope);

    // figure out if a new var is to be created
    NodeType t = get_var_value(scope, node->band.name).type;
    if (t == TERMINATOR) {
        create_variable(value, node->band.name, scope);
        free_node(value);
        return;
    }  
    change_var_value(scope, node->band.name, value, node->band.indicies, node->band.index_count);
    free_node(value);
    // update instead

}




void interpret_block(Node** ast, Node* block, Scope* scope) {
    switch (block->type) {
        case NODE_FOUG:
            foug(ast, block, scope);
            break;
        case NODE_TPOS:
            tpos(ast, block, scope); 
            break;
        case NODE_BAND:
            band(ast, block, scope);
            break;
        case NODE_GIVET:
            Node* condition = evaluate(ast, block->block.condition, scope);

            int do_givet = (condition->type == NODE_NUMBER && condition->number.value) || 
                            (condition->type == NODE_STRING && strlen(condition->string.string)) || 
                            (condition->type == NODE_LIST && condition->list.len);
            free_node(condition);

            if (do_givet) {
                for (int i = 0; i < block->block.statement_count; i++)
                    interpret_block(ast, block->block.block[i], scope);

            } else if (block->block.annars != NULL){
                for (int i = 0; i < block->block.annars->block.statement_count; i++)
                    interpret_block(ast, block->block.annars->block.block[i], scope);
            }
            break;
        case NODE_NAER:
            condition = evaluate(ast, block->block.condition, scope);
            while (condition->number.value) {
                for (int i = 0; i < block->block.statement_count; i++)
                    interpret_block(ast, block->block.block[i], scope);

                free_node(condition);
                condition = evaluate(ast, block->block.condition, scope);
            }
            free_node(condition);
            break;
        case NODE_RETURN:
            // get return value
            Node* ret = evaluate(ast, block->ret.value, scope);
            stack_push(&return_values, &ret);
            //free_node(ret);

            // set program counter to return pc
            int ret_pc;
            stack_pop(&return_pc, &ret_pc);
            current = ret_pc;
            break;
        case NODE_FUNCTION_CALL:
            call_function(ast, block, scope);
            break;
    }

    // debug print active scope
    //print_scope(scope);

}

void interpret_ast(Node** ast, int ast_size, Scope* main_scope){
    for (int i = 0; i < ast_size; i++) {
        Node* block = ast[i];
        interpret_block(ast, block, main_scope);
    }
}


void create_scope() {

    Scope s = {
        .capacity = 8,
        .top = 0,
        .variables = malloc(8*sizeof(Variable))
    };
    if (!s.variables) throw_error(ERR_MALLOC, NULL);

    stack_push(&scopes, &s);

    return;
        
}

int main(int argc, char **argv){
    //check for flags
    int flag_help = 0;      // -h --help
    int flag_version = 0;   // -v --version --ver
    int debug_level = 0;     // -d --debug
    int flag_unchecked = 0; // -u --unchecked

    for (int i = 0; i < argc; i++)
    {
        if ((strcmp(argv[i], "-h") == 0) || (strcmp(argv[i], "-H") == 0) || (strcmp(argv[i], "--help") == 0) || argc < 2)
        {
            flag_help = 1;
        }
        else if ((strcmp(argv[i], "-v") == 0 )|| (strcmp(argv[i], "-V") == 0) || (strcmp(argv[i], "--version") == 0) || (strcmp(argv[i], "--ver") == 0))
        {
            flag_version = 1;
        }
        else if ((strncmp(argv[i], "-d", 2) == 0 )|| (strncmp(argv[i], "-D", 2) == 0) || (strncmp(argv[i], "--debug", 7) == 0))
        {
            debug_level = 9;
            int argv_len = strlen(argv[i]);

            if (argv_len > 2 && strncmp(argv[i], "--", 2) != 0) {
                debug_level = atoi(argv[i]+2);
            } else if (argv_len > 7 && !strncmp(argv[i], "--debug", 7)){
                debug_level = atoi(argv[i]+7);
            }
        }
        else if ((strcmp(argv[i], "-u") == 0) || (strcmp(argv[i], "-U") == 0) || (strcmp(argv[i], "--unchecked") == 0))
        {
            flag_unchecked = 1;
        }
    }

    if (flag_version) {
        printf("Foglang version: %s\n", "Unknown");
        exit(0);
    }
    
    if (flag_help) {
        help(argc, argv);
        exit(0);
    }



    BultRet bult_ret = bult(argv[1], debug_level);
    String S_buff = bult_ret.buff;
    char* buff = S_buff.string;
    buff[S_buff.len] = '\0';
    int import_line_count = bult_ret.import_line_count;

    // init function lookup name stack
    stack_init(&func_names, sizeof(char*), 8);

    // setup function lookup pc stack
    stack_init(&func_pc, sizeof(int), 8);

    int tok_count;
    Token* tokens = tokenize(buff, &tok_count, debug_level);
    if (debug_level > 1) print_tokens(tokens, tok_count);
    free(buff);

    int ast_size;
    Node** ast = build_ast(tokens, tok_count, &ast_size, debug_level);
    if (debug_level > 1) print_ast(ast, "", 0, ast_size);

    for (int i = 0; i < tok_count; i++){
        if (tokens[i].type == STRING || tokens[i].type == IDENTIFIER) free(tokens[i].string.string);
    }
    free(tokens);

    // init variable stack
    stack_init(&scopes, sizeof(Scope), 8);
    // create main scope
    create_scope();
    Scope main_scope;
    stack_pop(&scopes, &main_scope);

    // init return value stack
    stack_init(&return_values, sizeof(Node*), 8);

    // init return pc stack
    stack_init(&return_pc, sizeof(int), 8);

    interpret_ast(ast, ast_size, &main_scope);

    for (int i = 0; i < ast_size; i++){
        free_node(ast[i]);
    }
    free(ast[ast_size]);
    free(ast);

    free_scope(&main_scope);
    free(scopes.data);

    for (int i = 0; i < return_values.top; i++) {
        Node** value = (Node**)return_values.data + i;
        free_node(*value);
    }
    free(return_values.data);
    free(return_pc.data);
    free(func_names.data);
    free(func_pc.data);

    return 0;

}