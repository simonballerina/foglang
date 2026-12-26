#include "foglang.h"

void free_scope(Scope* scope) {
    for (int i = 0; i < scope->top; i++) {
        free(scope->variables[i].name);
        free_node(scope->variables[i].value);
    }
    free(scope->variables);
}

void free_node(Node* node) {
    if (!node) return;
    if (node->type == NODE_STRING || node->type == NODE_IDENTIFIER) {
        free(node->string.string);
    }
    else if (node->type == NODE_LIST) {
        for (int i = 0; i < node->list.len; i++) {
            free_node(node->list.list[i]);
        }
        free(node->list.list);
    }
    else if (node->type == NODE_BINARY) {
        free_node(node->binary.left);
        free_node(node->binary.right);
    }
    else if (node->type == NODE_BAND) {
        free(node->band.name);
        free_node(node->band.value);
        for (int i = 0; i < node->band.index_count; i++) {
            free_node(node->band.indicies[i]);
        }
        free(node->band.indicies);
    }
    else if (node->type == NODE_GIVET || node->type == NODE_NAER || node->type == NODE_ANNARS || node->type == NODE_BOUL) {
        if (node->type == NODE_BOUL) {
            free(node->block.function_name);
            for (int i = 0; node->block.parameters[i] != NULL; i++) {
                free(node->block.parameters[i]);
            }
            free(node->block.parameters);
        } else {
            free_node(node->block.condition);
            free_node(node->block.annars);
        }
        for (int i = 0; i < node->block.statement_count; i++) {
            free_node(node->block.block[i]);
        }
        free(node->block.block);
    }
    else if (node->type == NODE_FUNCTION_CALL) {
        free(node->function.name);
        for (int i = 0; node->function.arguments[i] != NULL; i++) {
            free_node(node->function.arguments[i]);
        }
        free(node->function.arguments);
    }
    else if (node->type == NODE_RETURN) {
        free_node(node->ret.value);
    }
    else if (node->type == NODE_FOUG || node->type == NODE_TPOS) {
        free_node(node->foug.string);
    }
    free(node);
}

Node* clone_node(const Node* src) {
    Node* dst = calloc(1, sizeof(Node));
    if (!dst) {
        printf("Memory allocation failed for node clone\n");
        exit(1);
    }

    dst->type = src->type;

    switch (src->type) {
        case NODE_NULL:
            break;
        case NODE_NUMBER:
            dst->number.value = src->number.value;
            break;

        case NODE_STRING:
            dst->string.string = strdup(src->string.string);
            dst->string.is_svets = src->string.is_svets;
            break;
        case NODE_LIST:
            dst->list.len = src->list.len;
            dst->list.list = malloc(src->list.len * sizeof(Node*));
            if (!dst->list.list) {
                printf("Memory allocation failed for list clone\n");
                exit(1);
            }
            for (int i = 0; i < src->list.len; i++) {
                dst->list.list[i] = clone_node(src->list.list[i]);
            }
            break;

        case NODE_BINARY:
            dst->binary.left = clone_node(src->binary.left);
            dst->binary.right = clone_node(src->binary.right);
            dst->binary.op = src->binary.op;
            break;

        case NODE_FUNCTION_CALL:
            dst->function.name = strdup(src->function.name);
            // clone arguments array and each arg
            int arg_count = 0;
            while (src->function.arguments[arg_count] != NULL) {
                arg_count++;
            }
            dst->function.arguments = malloc((arg_count + 1) * sizeof(Node*));
            if (!dst->function.arguments) {
                printf("Memory allocation failed for function arguments clone\n");
                exit(1);
            }
            for (int i = 0; i < arg_count; i++) {
                dst->function.arguments[i] = clone_node(src->function.arguments[i]);
            }
            dst->function.arguments[arg_count] = NULL;

            break;
        case NODE_IDENTIFIER:
            dst->string.string = strdup(src->string.string);
            break;
        default:
            printf("Unhandled node type in clone_node, type: %d (%s)\n", src->type, node_type_to_str(src->type));
            exit(1);
    }

    return dst;
}

Node* clone_variable_value(UnnamedVariable v) {
    Node *result = calloc(1, sizeof *result);
    if (!result) throw_error(ERR_MALLOC, NULL);

    result->type = v.type;

    switch (v.type) {
        case NODE_NUMBER:
            result->number.value = v.number;
            break;

        case NODE_STRING:
            result->string.string = strdup(v.string.string);
            if (!result->string.string) throw_error(ERR_MALLOC, NULL);
            result->string.is_svets = v.string.is_svets;
            break;
        case NODE_LIST:
            result->list.len = v.list.len;
            if (v.list.len > 0) {
                result->list.list = malloc(v.list.len * sizeof(Node *));
                if (!result->list.list) throw_error(ERR_MALLOC, NULL);

                for (int i = 0; i < v.list.len; i++)
                    result->list.list[i] = clone_node(v.list.list[i]);
            }
            break;

        case NODE_NULL:
            break;

        default:
            free(result);
            throw_error(ERR_TYPE, "Unsupported variable value");
    }

    return result;
}


char *read_file(const char *filename)
{
    FILE *f = fopen(filename, "rb");
    if (!f)
        return NULL;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    char *buffer = malloc(size + 1);
    if (!buffer)
        return NULL;

    fread(buffer, 1, size, f);
    buffer[size] = '\0'; // null-terminate

    fclose(f);
    return buffer;
}

int compare_lists(Node* list_1, Node* list_2){
    if (list_1->list.len != list_2->list.len) return 0;

    int len = list_1->list.len;
    for (int i = 0; i < len; i++){
        NodeType eval_type_1 = list_1->list.list[i]->type;
        NodeType eval_type_2 = list_2->list.list[i]->type;
        if (eval_type_1 == eval_type_2) {
            switch (eval_type_1){
                case NODE_NUMBER:
                    if (!(list_1->list.list[i]->number.value == list_2->list.list[i]->number.value)) return 0;
                    break;
                case NODE_STRING:
                    if (strcmp(list_1->list.list[i]->string.string, list_2->list.list[i]->string.string) != 0) return 0;
                    break;
                case NODE_LIST:
                    if (compare_lists(list_1->list.list[i], list_2->list.list[i]) == 0) return 0;
                    break;
            }
        } else return 0;
    }

    return 1;
}

void help(int argc, char **argv) {
    printf("\
usage: foglang3 [--version] [--help] \n\
                <filepath> [--debug] [--unchecked]\n\
                <command> [<args>]\n\
\n\
Interpret a Foglang3 program: foglang3 <filepath>\n");
}



void print_red(char* str, const int print_backslash) {

    #ifdef _WIN32
        HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
        SetConsoleTextAttribute(hConsole, FOREGROUND_RED);
        fprintf(stderr, "%s", str);
        if (print_backslash) fprintf(stderr, "\n");
        SetConsoleTextAttribute(hConsole, 7);  // reset
    #else
        fprintf(stderr, "\033[31m%s\033[0m", str);
        if (print_backslash) putc('\n', stderr);
    #endif

}
