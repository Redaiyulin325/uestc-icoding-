
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define MAXN 3000
#define MAXLEN 32
#define MAXVAR 3000

typedef enum {
    IR_ASSIGN,
    IR_BINARY,
    IR_PRINT
} IRKind;

typedef struct {
    IRKind kind;
    char result[MAXLEN];
    char arg1[MAXLEN];
    char op[4];
    char arg2[MAXLEN];
    int deleted;
} IR;

IR code[MAXN];
int n;

/* ---------- 输出 ---------- */
void print_program(void) {
    for (int i = 0; i < n; i++) {
        if (code[i].deleted) continue;

        if (code[i].kind == IR_ASSIGN) {
            printf("%s = %s\n", code[i].result, code[i].arg1);
        } else if (code[i].kind == IR_BINARY) {
            printf("%s = %s %s %s\n",
                   code[i].result,
                   code[i].arg1,
                   code[i].op,
                   code[i].arg2);
        } else if (code[i].kind == IR_PRINT) {
            printf("print %s\n", code[i].arg1);
        }
    }
}

/* ================= 请补充的函数 ================= */

/* 判断 token 是否为十进制整数常量 */
static int is_const(const char *s) {
    if (*s == '-' || *s == '+') s++;
    if (!*s) return 0;
    while (*s) {
        if (!isdigit((unsigned char)*s)) return 0;
        s++;
    }
    return 1;
}

/* ---------- 常量表：变量 -> 常量值 ---------- */
static char cname[MAXVAR][MAXLEN];
static int  cval[MAXVAR];
static int  cnum;

static int cfind(const char *v) {
    int i;
    for (i = 0; i < cnum; i++)
        if (cname[i][0] && strcmp(cname[i], v) == 0) return i;
    return -1;
}
static void cset(const char *v, int val) {
    int k = cfind(v);
    if (k < 0) {
        strncpy(cname[cnum], v, MAXLEN - 1);
        cname[cnum][MAXLEN - 1] = 0;
        cval[cnum] = val;
        cnum++;
    } else {
        cval[k] = val;
    }
}
static void cerase(const char *v) {
    int k = cfind(v);
    if (k >= 0) cname[k][0] = 0;
}

/* ---------- 拷贝表：变量 -> 源变量 ---------- */
static char pname[MAXVAR][MAXLEN];
static char psrc[MAXVAR][MAXLEN];
static int  pnum;

static int pfind(const char *v) {
    int i;
    for (i = 0; i < pnum; i++)
        if (pname[i][0] && strcmp(pname[i], v) == 0) return i;
    return -1;
}
static void pset(const char *v, const char *s) {
    int k = pfind(v);
    if (k < 0) {
        strncpy(pname[pnum], v, MAXLEN - 1);
        pname[pnum][MAXLEN - 1] = 0;
        strncpy(psrc[pnum], s, MAXLEN - 1);
        psrc[pnum][MAXLEN - 1] = 0;
        pnum++;
    } else {
        strncpy(psrc[k], s, MAXLEN - 1);
        psrc[k][MAXLEN - 1] = 0;
    }
}
static void perase(const char *v) {
    int k = pfind(v);
    if (k >= 0) pname[k][0] = 0;
}
/* 源变量 v 被重新赋值：所有以 v 为源的拷贝关系失效 */
static void perase_src(const char *v) {
    int i;
    for (i = 0; i < pnum; i++)
        if (pname[i][0] && strcmp(psrc[i], v) == 0) pname[i][0] = 0;
}

/* ---------- 1. 常量传播 ---------- */
static int pass_const_prop(void) {
    int changed = 0, i;
    cnum = 0;
    for (i = 0; i < n; i++) {
        IR *in = &code[i];
        char buf[MAXLEN];
        int k;
        if (in->deleted) continue;

        if (in->kind == IR_PRINT) {
            k = cfind(in->arg1);
            if (k >= 0) {
                sprintf(buf, "%d", cval[k]);
                if (strcmp(in->arg1, buf) != 0) {   /* 文本确实变化才记为改变 */
                    strcpy(in->arg1, buf);
                    changed = 1;
                }
            }
        } else if (in->kind == IR_ASSIGN) {         /* x = y */
            k = cfind(in->arg1);
            if (k >= 0) {                           /* y 是已知常量 */
                sprintf(buf, "%d", cval[k]);
                if (strcmp(in->arg1, buf) != 0) {
                    strcpy(in->arg1, buf);
                    changed = 1;
                }
                cset(in->result, cval[k]);          /* x 也变为已知常量 */
            } else if (is_const(in->arg1)) {        /* x = 5 */
                cset(in->result, atoi(in->arg1));
            } else {                                /* x = 变量 */
                cerase(in->result);
            }
        } else {                                    /* x = y op z */
            k = cfind(in->arg1);
            if (k >= 0) {
                sprintf(buf, "%d", cval[k]);
                if (strcmp(in->arg1, buf) != 0) {
                    strcpy(in->arg1, buf);
                    changed = 1;
                }
            }
            k = cfind(in->arg2);
            if (k >= 0) {
                sprintf(buf, "%d", cval[k]);
                if (strcmp(in->arg2, buf) != 0) {
                    strcpy(in->arg2, buf);
                    changed = 1;
                }
            }
            cerase(in->result);                     /* x 被重新赋值 */
        }
    }
    return changed;
}

/* ---------- 2. 拷贝传播 ---------- */
static int pass_copy_prop(void) {
    int changed = 0, i;
    pnum = 0;
    for (i = 0; i < n; i++) {
        IR *in = &code[i];
        int k;
        if (in->deleted) continue;

        if (in->kind == IR_PRINT) {
            k = pfind(in->arg1);
            if (k >= 0 && strcmp(in->arg1, psrc[k]) != 0) {
                strcpy(in->arg1, psrc[k]);
                changed = 1;
            }
        } else if (in->kind == IR_BINARY) {         /* x = y op z */
            k = pfind(in->arg1);
            if (k >= 0 && strcmp(in->arg1, psrc[k]) != 0) {
                strcpy(in->arg1, psrc[k]);
                changed = 1;
            }
            k = pfind(in->arg2);
            if (k >= 0 && strcmp(in->arg2, psrc[k]) != 0) {
                strcpy(in->arg2, psrc[k]);
                changed = 1;
            }
            perase(in->result);                     /* x 被重新赋值 */
            perase_src(in->result);                 /* 以 x 为源的拷贝失效 */
        } else {                                    /* x = y（拷贝指令） */
            perase(in->result);
            perase_src(in->result);
            k = pfind(in->arg1);
            if (k >= 0 && strcmp(in->arg1, psrc[k]) != 0) {
                strcpy(in->arg1, psrc[k]);
                changed = 1;
            }
            pset(in->result, in->arg1);             /* 记录新拷贝关系 */
        }
    }
    return changed;
}

/* ---------- 3. 常量折叠 ---------- */
static int pass_fold(void) {
    int changed = 0, i;
    for (i = 0; i < n; i++) {
        IR *in = &code[i];
        int a, b, r;
        if (in->deleted || in->kind != IR_BINARY) continue;
        if (!is_const(in->arg1) || !is_const(in->arg2)) continue;
        if (in->op[0] == '/' && atoi(in->arg2) == 0) continue;   /* 防御：除数为 0 不折叠 */
        a = atoi(in->arg1);
        b = atoi(in->arg2);
        switch (in->op[0]) {
            case '+': r = a + b; break;
            case '-': r = a - b; break;
            case '*': r = a * b; break;
            default:  r = a / b; break;             /* 题目保证除数不为 0 */
        }
        in->kind = IR_ASSIGN;
        sprintf(in->arg1, "%d", r);
        changed = 1;
    }
    return changed;
}

/* ---------- 4. 代数化简 ---------- */
static int is_c0(const char *s) { return is_const(s) && atoi(s) == 0; }
static int is_c1(const char *s) { return is_const(s) && atoi(s) == 1; }

static int pass_algebraic(void) {
    int changed = 0, i;
    for (i = 0; i < n; i++) {
        IR *in = &code[i];
        if (in->deleted || in->kind != IR_BINARY) continue;
        if (in->op[0] == '+') {
            if (is_c0(in->arg2)) {                  /* x = y + 0 -> x = y */
                in->kind = IR_ASSIGN;
                changed = 1;
            } else if (is_c0(in->arg1)) {           /* x = 0 + y -> x = y */
                strcpy(in->arg1, in->arg2);
                in->kind = IR_ASSIGN;
                changed = 1;
            }
        } else if (in->op[0] == '-') {
            if (is_c0(in->arg2)) {                  /* x = y - 0 -> x = y */
                in->kind = IR_ASSIGN;
                changed = 1;
            }
            /* 注意：x = 0 - y 不能化简 */
        } else if (in->op[0] == '*') {
            if (is_c0(in->arg1) || is_c0(in->arg2)) {   /* x = y*0 / 0*y -> x = 0 */
                strcpy(in->arg1, "0");
                in->kind = IR_ASSIGN;
                changed = 1;
            } else if (is_c1(in->arg2)) {           /* x = y * 1 -> x = y */
                in->kind = IR_ASSIGN;
                changed = 1;
            } else if (is_c1(in->arg1)) {           /* x = 1 * y -> x = y */
                strcpy(in->arg1, in->arg2);
                in->kind = IR_ASSIGN;
                changed = 1;
            }
        } else if (in->op[0] == '/') {
            if (is_c1(in->arg2)) {                  /* x = y / 1 -> x = y */
                in->kind = IR_ASSIGN;
                changed = 1;
            }
            /* 注意：x = 0 / y 不做化简 */
        }
    }
    return changed;
}

/* ---------- 5. 死代码删除 ---------- */
static char uname[MAXVAR][MAXLEN];
static int  unum;

static int ufind(const char *v) {
    int i;
    for (i = 0; i < unum; i++)
        if (uname[i][0] && strcmp(uname[i], v) == 0) return i;
    return -1;
}
static void uadd(const char *v) {
    if (ufind(v) < 0) {
        strncpy(uname[unum], v, MAXLEN - 1);
        uname[unum][MAXLEN - 1] = 0;
        unum++;
    }
}
static void uerase(const char *v) {
    int k = ufind(v);
    if (k >= 0) uname[k][0] = 0;
}

static int pass_dce(void) {
    int changed = 0, i;
    unum = 0;
    for (i = n - 1; i >= 0; i--) {          /* 从后往前扫描 */
        IR *in = &code[i];
        if (in->deleted) continue;
        if (in->kind == IR_PRINT) {         /* print 不能删除 */
            uadd(in->arg1);
        } else if (ufind(in->result) >= 0) {   /* 结果在后面被使用，保留 */
            uerase(in->result);
            uadd(in->arg1);
            if (in->kind == IR_BINARY) uadd(in->arg2);
        } else {                            /* 死代码：标记删除 */
            in->deleted = 1;
            changed = 1;
        }
    }
    return changed;
}

/* ---------- 解析一行三地址码 ---------- */
static int parse_line(const char *line, IR *in) {
    char t[5][MAXLEN];
    int cnt = 0, l;
    const char *p = line;
    memset(in, 0, sizeof(*in));
    while (*p && cnt < 5) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        l = 0;
        while (p[l] && !isspace((unsigned char)p[l]) && l < MAXLEN - 1) {
            t[cnt][l] = p[l];
            l++;
        }
        t[cnt][l] = 0;
        cnt++;
        p += l;
    }
    if (cnt == 2 && strcmp(t[0], "print") == 0) {
        in->kind = IR_PRINT;
        snprintf(in->arg1, MAXLEN, "%s", t[1]);
    } else if (cnt == 3 && strcmp(t[1], "=") == 0) {
        in->kind = IR_ASSIGN;
        snprintf(in->result, MAXLEN, "%s", t[0]);
        snprintf(in->arg1, MAXLEN, "%s", t[2]);
    } else if (cnt == 5 && strcmp(t[1], "=") == 0) {
        in->kind = IR_BINARY;
        snprintf(in->result, MAXLEN, "%s", t[0]);
        snprintf(in->arg1, MAXLEN, "%s", t[2]);
        in->op[0] = t[3][0];
        in->op[1] = 0;
        snprintf(in->arg2, MAXLEN, "%s", t[4]);
    } else {
        return 0;
    }
    return 1;
}

int main(void) {
    static char line[256];
    int changed, i;

    if (!fgets(line, sizeof(line), stdin)) return 0;
    n = atoi(line);
    if (n > MAXN) n = MAXN;
    for (i = 0; i < n; i++) {
        if (!fgets(line, sizeof(line), stdin)) break;
        parse_line(line, &code[i]);
    }

    do {
        changed = 0;
        changed |= pass_const_prop();
        changed |= pass_copy_prop();
        changed |= pass_fold();
        changed |= pass_algebraic();
        changed |= pass_dce();
    } while (changed);

    print_program();
    return 0;
}
