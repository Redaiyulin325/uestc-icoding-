#include "rdlab2.h"

/* 前向声明：实验平台提供的函数 */
past rd_block();
past rd_array_subscripts();
past newAstNode();
past newInt(int value);

/* 前向声明：本文件内相互递归调用的函数 */
past rd_primary_exp();
past rd_unary_exp();
past rd_mul_exp();
past rd_add_exp();
past rd_relexp();
past rd_call_paras();
past rd_eq_exp();
past rd_l_and_exp();
past rd_l_or_exp();
past rd_stmt();

/* ===================== AST 结点构造函数 ===================== */

past newBinaryOper(int oper, past left, past right) {
    past node = newAstNode();
    node->nodeType = BINARY_OPERATOR;
    node->ivalue = oper;
    node->left = left;
    node->right = right;
    return node;
}

past newDeclRefExp(char *name, past left, past right) {
    past node = newAstNode();
    node->nodeType = DECL_REF_EXPR;
    node->svalue = name;
    node->left = left;
    node->right = right;
    return node;
}

past newWhileStmt(past condition, past body) {
    past node = newAstNode();
    node->nodeType = WHILE_STMT;
    node->left = condition;
    node->right = body;
    return node;
}

past newIfStmt(past condition, past ifBody, past elseBody) {
    past node = newAstNode();
    node->nodeType = IF_STMT;
    node->if_cond = condition;
    node->left = ifBody;
    node->right = elseBody;
    return node;
}

past newBreakStmt() {
    past node = newAstNode();
    node->nodeType = BREAK_STMT;
    return node;
}

past newContinueStmt() {
    past node = newAstNode();
    node->nodeType = CONTINUE_STMT;
    return node;
}

past newReturnStmt(past left, past right) {
    past node = newAstNode();
    node->nodeType = RETURN_STMT;
    node->left = left;
    node->right = right;
    return node;
}

/* ===================== 表达式各层级 ===================== */

/* PrimaryExp: Y_LPAR Exp Y_RPAR | LVal | num_INT | num_FLOAT */
past rd_primary_exp() {
    past node = NULL;

    if (cur_token.token == Y_LPAR) {
        advance();
        node = rd_add_exp();
        if (cur_token.token != Y_RPAR) return NULL;
        advance();
    } else if (cur_token.token == Y_ID) {        /* LVal */
        char *s = cur_token.attr.svalue;
        past arr = rd_array_subscripts();        /* 平台已实现 */
        node = newDeclRefExp(s, arr, NULL);
        advance();
    } else if (cur_token.token == num_INT) {
        node = newInt(cur_token.attr.ivalue);
        advance();
    } else if (cur_token.token == num_FLOAT) {
        node = newAstNode();
        node->nodeType = FLOATING_LITERAL;
        node->fvalue = cur_token.attr.fvalue;
        advance();
    }
    return node;
}

/* UnaryExp: PrimaryExp | Y_ID ( [CallParams] ) | (+|-|!) UnaryExp */
past rd_unary_exp() {
    past node = rd_primary_exp();

    while (node == NULL) {
        if (cur_token.token == Y_ID) {           /* 函数调用 */
            char *s = cur_token.attr.svalue;
            advance();
            if (cur_token.token == Y_LPAR) {
                advance();
                past params = NULL;
                if (cur_token.token != Y_RPAR) {
                    params = rd_call_paras();    /* 本题要求完成 */
                }
                node = newDeclRefExp(s, params, NULL);
            }
        } else if (cur_token.token == Y_ADD ||
                   cur_token.token == Y_SUB ||
                   cur_token.token == Y_NOT) {
            int oper = cur_token.token;
            advance();
            past operand = rd_unary_exp();
            node = newBinaryOper(oper, NULL, operand);
        } else {
            return NULL;
        }
    }
    return node;
}

/* MulExp: UnaryExp { (*|/|%) UnaryExp } */
past rd_mul_exp() {
    past left = rd_unary_exp();
    while (cur_token.token == Y_MUL ||
           cur_token.token == Y_DIV ||
           cur_token.token == Y_MODULO) {
        int oper = cur_token.token;
        advance();
        past right = rd_unary_exp();
        left = newBinaryOper(oper, left, right);
    }
    return left;
}

/* AddExp: MulExp { (+|-) MulExp } */
past rd_add_exp() {
    past left = rd_mul_exp();
    while (cur_token.token == Y_ADD || cur_token.token == Y_SUB) {
        int oper = cur_token.token;
        advance();
        past right = rd_mul_exp();
        left = newBinaryOper(oper, left, right);
    }
    return left;
}

/* ===================== 本题要求完成的三个函数 ===================== */

/* RelExp: AddExp
 *       | AddExp Y_LESS   RelExp
 *       | AddExp Y_GREAT  RelExp
 *       | AddExp Y_LESSEQ RelExp
 *       | AddExp Y_GREATEQ RelExp */
past rd_relexp() {
    past left = rd_add_exp();

    while (1) {
        switch (cur_token.token) {
            case Y_LESS:
            case Y_LESSEQ:
            case Y_GREAT:
            case Y_GREATEQ: {
                int oper = cur_token.token;
                advance();
                past right = rd_add_exp();
                left = newBinaryOper(oper, left, right);
                break;
            }
            default:
                return left;
        }
    }
}

/* CallParams: Exp | Exp Y_COMMA CallParams
 * 多个实参并列，用 next 指针串联 */
past rd_call_paras() {
    past head = rd_add_exp();
    past current = head;

    while (cur_token.token == Y_COMMA) {
        advance();
        past new_node = rd_add_exp();
        current->next = new_node;
        current = current->next;
    }
    return head;
}

/* Stmt: LVal = Exp ; | ; | Exp ; | Block
 *     | while ( LOrExp ) Stmt
 *     | if ( LOrExp ) Stmt [else Stmt]
 *     | break ; | continue ; | return [Exp] ; */
past rd_stmt() {
    switch (cur_token.token) {
        case Y_ID: {                             /* 赋值语句 */
            char *s = cur_token.attr.svalue;
            past arr = rd_array_subscripts();
            past lval = newDeclRefExp(s, arr, NULL);
            advance();
            if (cur_token.token != Y_ASSIGN) return NULL;
            advance();
            past right = rd_add_exp();
            if (cur_token.token != Y_SEMICOLON) return NULL;
            advance();
            return newBinaryOper(Y_ASSIGN, lval, right);
        }
        case Y_SEMICOLON:                        /* 空语句 */
            advance();
            return NULL;
        case Y_LBRACKET: {                       /* Block */
            advance();
            past block = rd_block();
            if (cur_token.token != Y_RBRACKET) return NULL;
            advance();
            return block;
        }
        case Y_WHILE: {                          /* while 语句 */
            advance();
            if (cur_token.token != Y_LPAR) return NULL;
            advance();
            past condition = rd_l_or_exp();
            if (cur_token.token != Y_RPAR) return NULL;
            advance();
            past body = rd_stmt();
            return newWhileStmt(condition, body);
        }
        case Y_IF: {                             /* if [else] 语句 */
            advance();
            if (cur_token.token != Y_LPAR) return NULL;
            advance();
            past condition = rd_l_or_exp();
            if (cur_token.token != Y_RPAR) return NULL;
            advance();
            past if_stmt = rd_stmt();
            if (cur_token.token != Y_ELSE)
                return newIfStmt(condition, if_stmt, NULL);
            advance();
            past else_stmt = rd_stmt();
            return newIfStmt(condition, if_stmt, else_stmt);
        }
        case Y_BREAK:                            /* break ; */
            advance();
            if (cur_token.token != Y_SEMICOLON) return NULL;
            advance();
            return newBreakStmt();
        case Y_CONTINUE:                         /* continue ; */
            advance();
            if (cur_token.token != Y_SEMICOLON) return NULL;
            advance();
            return newContinueStmt();
        case Y_RETURN: {                         /* return [Exp] ; */
            advance();
            past left = rd_add_exp();
            if (cur_token.token != Y_SEMICOLON) return NULL;
            advance();
            return newReturnStmt(left, NULL);
        }
        default:
            return NULL;
    }
}

/* ===================== 条件表达式各层级 ===================== */

/* EqExp: RelExp { (==|!=) RelExp } */
past rd_eq_exp() {
    past left = rd_relexp();
    while (cur_token.token == Y_EQ || cur_token.token == Y_NOTEQ) {
        int oper = cur_token.token;
        advance();
        past right = rd_relexp();
        left = newBinaryOper(oper, left, right);
    }
    return left;
}

/* LAndExp: EqExp { && EqExp } */
past rd_l_and_exp() {
    past left = rd_eq_exp();
    while (cur_token.token == Y_AND) {
        int oper = cur_token.token;
        advance();
        past right = rd_eq_exp();
        left = newBinaryOper(oper, left, right);
    }
    return left;
}

/* LOrExp: LAndExp { || LAndExp } */
past rd_l_or_exp() {
    past left = rd_l_and_exp();
    while (cur_token.token == Y_OR) {
        int oper = cur_token.token;
        advance();
        past right = rd_l_and_exp();
        left = newBinaryOper(oper, left, right);
    }
    return left;
}
