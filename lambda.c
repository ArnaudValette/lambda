#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define _r(e) return e;
#define _throw(c, ...)                                                         \
  {                                                                            \
    fprintf(stderr, __VA_ARGS__);                                              \
    return c;                                                                  \
  }

typedef enum { LAMBDA, IDENT, DOT, LPAREN, RPAREN, END } Token_type;

typedef struct token {
  Token_type type;
  char value;
} Token;

typedef enum {
  _LAMBDA,
  _IDENT,
  _APPLICATION,
} Atom_type;

typedef struct atom {
  Atom_type type;
  union {
    struct {
      char name;
    } ident;
    struct {
      char param;
      struct atom *body;
    } lambda;
    struct {
      struct atom *left;
      struct atom *right;
    } app;
  } as;
} Atom;

enum PREC {
  LAMBDA_PREC = 1,
  APP_PREC = 20,
};

uint8_t checkalpha(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ? 1 : 0;
}

uint64_t lexer(char *source, Token **out) {
  char c;
  uint64_t curr = 0, cid = 0;
  size_t cap = 256;
  size_t sz = cap * sizeof(Token);
  /* We will manage a poor-man's dynamic buffer */
  Token *base = malloc(sz);
  if (base == NULL) {
    return 0;
  }
  while (1) {
    c = source[cid++];
    if (curr + 1 >= cap) {
      /* Grow the buffer if too small */
      Token *ext = malloc(sz * 2);
      if (ext == NULL) {
        free(base);
        return 0;
      }
      memcpy(ext, base, sz);
      sz = sz * 2;
      cap = cap * 2;
      /* Switch buffers and free the previous one */
      free(base);
      base = ext;
    }
    if (c == -50 && source[cid++] == -69) {
      base[curr].type = LAMBDA;
      base[curr++].value = '\0';
    } else if (c == '.') {
      base[curr].type = DOT;
      base[curr++].value = '\0';
    } else if (c == '(') {
      base[curr].type = LPAREN;
      base[curr++].value = '\0';
    } else if (c == ')') {
      base[curr].type = RPAREN;
      base[curr++].value = '\0';
    } else if (checkalpha(c)) {
      base[curr].type = IDENT;
      base[curr++].value = c;
    } else if (c == '\0') {
      base[curr].type = END;
      base[curr++].value = '\0';
      break;
    } else if (c == ' ') {
      /* do nothing */
    } else {
      free(base);
      return 0;
    }
  }
  *out = base;
  return curr;
}

int consume_ident(Token *ts, uint64_t len, uint64_t *curr, char *c) {
  if (*curr >= len)
    return 0;
  if (ts[(*curr)].type == IDENT) {
    *c = ts[(*curr)].value;
    (*curr)++;
    return 1;
  }
  return 0;
}

int consume_dot(Token *ts, uint64_t len, uint64_t *curr) {
  if (*curr >= len)
    return 0;
  if (ts[(*curr)].type == DOT) {
    (*curr)++;
    return 1;
  }
  return 0;
}

int consume_rparen(Token *ts, uint64_t len, uint64_t *curr) {
  if (*curr >= len)
    return 0;
  if (ts[*curr].type == RPAREN) {
    (*curr)++;
    return 1;
  }
  return 0;
}

Atom *parse(uint8_t min_prec, Token *tokens, uint64_t len, uint64_t *curr);

void free_atoms(Atom *root) {
  switch (root->type) {
  case _LAMBDA:
    free_atoms(root->as.lambda.body);
    free(root);
    break;
  case _APPLICATION:
    free_atoms(root->as.app.left);
    free_atoms(root->as.app.right);
    free(root);
    break;
  default:
    free(root);
  }
}

Atom *nud(Token *ts, uint64_t len, uint64_t *curr) {
  char c;
  if ((*curr) >= len)
    return NULL;
  Token t = ts[(*curr)++];
  Atom *a = NULL;
  switch (t.type) {
  case LAMBDA:
    if (!consume_ident(ts, len, curr, &c))
      break;
    if (!consume_dot(ts, len, curr))
      break;
    Atom *body = parse(LAMBDA_PREC, ts, len, curr);
    if (body == NULL)
      break;
    a = malloc(sizeof(Atom));
    if (a == NULL)
      break;
    a->type = _LAMBDA;
    a->as.lambda.param = c;
    a->as.lambda.body = body;
    return a;
  case IDENT:
    a = malloc(sizeof(Atom));
    if (a == NULL)
      break;
    a->type = _IDENT;
    a->as.ident.name = t.value;
    return a;
  case LPAREN:
    a = parse(0, ts, len, curr);
    if (a == NULL)
      break;
    if (!consume_rparen(ts, len, curr)) {
      free_atoms(a);
      break;
    }
    return a;
  default:
    break;
  }
  free(a);
  return NULL;
}

uint8_t can_start_atom(Token *ts, uint64_t len, uint64_t curr) {
  if (curr >= len)
    return 0;
  Token t = ts[curr];
  return t.type == IDENT || t.type == LAMBDA || t.type == LPAREN;
}

Atom *App(Atom *left, Atom *right) {
  Atom *app = malloc(sizeof(Atom));
  if (app == NULL)
    return NULL;
  app->type = _APPLICATION;
  app->as.app.left = left;
  app->as.app.right = right;
  return app;
}

Atom *parse(uint8_t min_prec, Token *tokens, uint64_t len, uint64_t *curr) {
  Atom *right;
  Atom *left = nud(tokens, len, curr);
  if (left == NULL)
    return NULL;

  while (can_start_atom(tokens, len, *curr) && APP_PREC >= min_prec) {
    right = parse(APP_PREC + 1, tokens, len, curr);
    if (right == NULL)
      goto no_right;
    left = App(left, right);
    if (left == NULL)
      goto no_left;
  }
  return left;

no_right:
  free_atoms(left);
  return NULL;

no_left:
  free_atoms(left);
  free_atoms(right);
  return NULL;
}

Atom *get_ast(Token *ts, uint64_t len) {
  uint64_t curr = 0;
  Atom *ast = parse(0, ts, len, &curr);
  if (ast == NULL) {
    fprintf(stderr, "Error while parsing \n");
  }
  if (ts[curr].type != END) {
    fprintf(stderr, "Last token is not END\n");
  }
  return ast;
}

/* -------------------------------------------------- */
/* -------------------------------------------------- */
/* -------------------------------------------------- */
/* -------------------------------------------------- */
/* -------------------------------------------------- */
/* -------------------------------------------------- */

void print_prefix(int level, int is_last[]) {
  for (int i = 0; i < level; i++) {
    if (is_last[i]) {
      printf("    ");
    } else {
      printf("│   ");
    }
  }
}

void describe_ast(Atom *root, int depth, int is_last[]) {
  if (!root)
    return;

  print_prefix(depth, is_last);

  switch (root->type) {
  case _APPLICATION:
    printf("Application\n");

    is_last[depth] = 0;
    print_prefix(depth, is_last);
    printf("├── LEFT\n");
    describe_ast(root->as.app.left, depth + 1, is_last);

    is_last[depth] = 1;
    print_prefix(depth, is_last);
    printf("└── RIGHT\n");
    describe_ast(root->as.app.right, depth + 1, is_last);
    break;

  case _LAMBDA:
    printf("Lambda(%c)\n", root->as.lambda.param);

    is_last[depth] = 1;
    print_prefix(depth, is_last);
    printf("└── BODY\n");
    describe_ast(root->as.lambda.body, depth + 1, is_last);
    break;

  case _IDENT:
    printf("Ident(%c)\n", root->as.ident.name);
    break;
  }
}

int main(int c, char **v) {
  if (c != 2) {
    fprintf(stderr, "usage: lambda <expr>\n");
    _r(1);
  }
  int i = 0;
  while (v[1][i] != '\0') {
    i++;
  }

  Token *tokens;
  uint64_t len = lexer(v[1], &tokens);
  if (len) {
    for (uint64_t i = 0; i < len; i++) {
      Token curr = tokens[i];
      switch (curr.type) {
      case LAMBDA:
        printf("%c%c", -50, -69);
        break;
      case DOT:
        printf(".");
        break;
      case IDENT:
        printf("%c", curr.value);
        break;
      case LPAREN:
        printf("(");
        break;
      case RPAREN:
        printf(")");
        break;
      case END:
        printf("\n");
        break;
      default:
        break;
      }
    }
    Atom *root = get_ast(tokens, len);
    int is_last[64] = {0};
    describe_ast(root, 0, is_last);
    free_atoms(root);
    free(tokens);
    _r(0);
  } else {
    free(tokens);
    _r(1);
  }
}
