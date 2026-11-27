
#include "foglang.h"

void foglang_exit(Node** args, int argc){
    
    if (argc != 1 && argc != 0){
        printf("Function '%s' expects %d or %d arguments, got %d\n", "exit", 1, 0, argc);
        exit(1);
    }
    if (argc == 0) exit(0);

    if (args[0]->type != NODE_NUMBER){
        printf("exit(): Expected number, got %s\n", node_type_to_str(args[0]->type));
        exit(1);
    }
    exit(args[0]->number.value);
}

void foglang_len(Node** args, int argc){
    
    if (argc != 1){
        printf("Function '%s' expects %d arguments, got %d\n", "len", 1, argc);
        exit(1);
    }

    if (args[0]->type == NODE_LIST){

        Node* ret = make_num(args[0]->list.len);
        stack_push(&return_values, &ret);

    } else if (args[0]->type == NODE_STRING){
    
        Node* ret = make_num(strlen(args[0]->string.string));
        stack_push(&return_values, &ret);

    } else {
        printf("len(): Expected iterable, got %s\n", node_type_to_str(args[0]->type));
        exit(1);
    }
    return;
}
