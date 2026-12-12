// Plugin: Bash syntax highlighting lexer
// Author: Big Pickle
// Rewritten: 2026

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bash_lexer.h"

static int u32_isspace(uint32_t cp)
{
	return cp <= UINT8_MAX && isspace((unsigned char)cp) != 0;
}

static int u32_isalpha(uint32_t cp)
{
	return cp <= UINT8_MAX && isalpha((unsigned char)cp) != 0;
}

static int u32_isalnum(uint32_t cp)
{
	return cp <= UINT8_MAX && isalnum((unsigned char)cp) != 0;
}

static int u32_isdigit(uint32_t cp)
{
	return cp >= U'0' && cp <= U'9';
}

int is_bash_word_char(uint32_t c)
{
	return u32_isalnum(c) || c == U'_';
}

static int is_name_start(uint32_t c)
{
	return u32_isalpha(c) || c == U'_';
}

static int is_name_char(uint32_t c)
{
	return u32_isalnum(c) || c == U'_';
}

static int is_special_param(uint32_t c)
{
	return c == U'@' || c == U'*' || c == U'#' || c == U'?' ||
		c == U'-' || c == U'$' || c == U'!' || c == U'0';
}

struct keyword {
	const char* name;
	uint8_t len;
	enum highlight hl;
};

struct word {
	const char* name;
	uint8_t len;
};

static const char comment_fmt[] = "#";
static const char* extensions[] = {".sh", ".bash"};
static const char* reserved_filenames[] = {
	".bashrc",
	".bash_profile",
	".bash_login",
	".bash_logout",
	".profile",
	"PKGBUILD",
};

static const struct pair BASH_PAIRS[] = {
	{'{', '}', 1, 1},
	{'(', ')', 1, 1},
	{'[', ']', 0, 1},
	{'"', '"', 0, 1},
	{'\'', '\'', 0, 1},
	{'`', '`', 0, 1},
};

static const struct keyword BASH_KEYWORDS[] = {
	{"if", 2, HL_KEYWORD},		  {"then", 4, HL_KEYWORD},
	{"else", 4, HL_KEYWORD},	  {"elif", 4, HL_KEYWORD},
	{"fi", 2, HL_KEYWORD},		  {"case", 4, HL_KEYWORD},
	{"esac", 4, HL_KEYWORD},	  {"for", 3, HL_KEYWORD},
	{"select", 6, HL_KEYWORD},	  {"while", 5, HL_KEYWORD},
	{"until", 5, HL_KEYWORD},	  {"do", 2, HL_KEYWORD},
	{"done", 4, HL_KEYWORD},	  {"in", 2, HL_KEYWORD},
	{"function", 8, HL_KEYWORD},  {"time", 4, HL_KEYWORD},
	{"coproc", 6, HL_KEYWORD},	  {"!", 1, HL_KEYWORD},

	{"local", 5, HL_SPECIFIER},	  {"declare", 7, HL_SPECIFIER},
	{"typeset", 7, HL_SPECIFIER}, {"readonly", 8, HL_SPECIFIER},
	{"export", 6, HL_SPECIFIER},  {"unset", 5, HL_SPECIFIER},

	{"true", 4, HL_CONSTANT},	  {"false", 5, HL_CONSTANT},
};

static const struct word BASH_BUILTINS[] = {
	{"source", 6},	{"alias", 5},	{"bg", 2},		 {"bind", 4},
	{"break", 5},	{"builtin", 7}, {"caller", 6},	 {"cd", 2},
	{"command", 7}, {"compgen", 7}, {"complete", 8}, {"continue", 8},
	{"dirs", 4},	{"disown", 6},	{"echo", 4},	 {"enable", 6},
	{"eval", 4},	{"exec", 4},	{"exit", 4},	 {"fc", 2},
	{"fg", 2},		{"getopts", 7}, {"hash", 4},	 {"help", 4},
	{"history", 7}, {"jobs", 4},	{"kill", 4},	 {"let", 3},
	{"logout", 6},	{"mapfile", 7}, {"popd", 4},	 {"printf", 6},
	{"pushd", 5},	{"pwd", 3},		{"read", 4},	 {"readarray", 9},
	{"return", 6},	{"set", 3},		{"shift", 5},	 {"shopt", 5},
	{"suspend", 7}, {"test", 4},	{"trap", 4},	 {"type", 4},
	{"ulimit", 6},	{"umask", 5},	{"unalias", 7},	 {"wait", 4},
	{".", 1},
};

static const struct word BASH_COMMON_CMDS[] = {
	{"grep", 4},	 {"egrep", 5},	  {"fgrep", 5},	 {"sed", 3},
	{"awk", 3},		 {"cut", 3},	  {"sort", 4},	 {"uniq", 4},
	{"tr", 2},		 {"head", 4},	  {"tail", 4},	 {"less", 4},
	{"more", 4},	 {"wc", 2},		  {"diff", 4},	 {"xargs", 5},
	{"tee", 3},		 {"find", 4},	  {"cat", 3},	 {"ls", 2},
	{"cp", 2},		 {"mv", 2},		  {"rm", 2},	 {"mkdir", 5},
	{"touch", 5},	 {"chmod", 5},	  {"chown", 5},	 {"ln", 2},
	{"ps", 2},		 {"kill", 4},	  {"pkill", 5},	 {"pgrep", 5},
	{"env", 3},		 {"printf", 6},	  {"curl", 4},	 {"wget", 4},
	{"ssh", 3},		 {"scp", 3},	  {"rsync", 5},	 {"tar", 3},
	{"gzip", 4},	 {"gunzip", 6},	  {"git", 3},	 {"make", 4},
	{"cmake", 5},	 {"gcc", 3},	  {"g++", 3},	 {"clang", 5},
	{"python", 6},	 {"python3", 7},  {"node", 4},	 {"npm", 3},
	{"sudo", 4},	 {"su", 2},		  {"echo", 4},	 {"printf", 6},
	{"date", 4},	 {"sleep", 5},	  {"mktemp", 6}, {"dirname", 7},
	{"basename", 8}, {"realpath", 8}, {"stat", 4},	 {"dd", 2},
	{"mount", 5},	 {"umount", 6},	  {"tar", 3},	 {"sed", 3},
	{"awk", 3},
};

#define KW_COUNT ARRAY_SIZE(BASH_KEYWORDS)
#define BUILTIN_COUNT ARRAY_SIZE(BASH_BUILTINS)
#define CMD_COUNT ARRAY_SIZE(BASH_COMMON_CMDS)

static int
eq_word(const uint32_t* s, size_t len, const char* lit, uint8_t n)
{
	if (len != n) {
		return 0;
	}
	for (size_t i = 0; i < n; i++) {
		if (s[i] != (unsigned char)lit[i]) {
			return 0;
		}
	}
	return 1;
}

static int
find_keyword(const uint32_t* s, size_t len, enum highlight* hl)
{
	for (size_t i = 0; i < KW_COUNT; i++) {
		if (eq_word(
				s, len, BASH_KEYWORDS[i].name, BASH_KEYWORDS[i].len))
		{
			*hl = BASH_KEYWORDS[i].hl;
			return 1;
		}
	}
	return 0;
}

static int in_word_list(
	const uint32_t* s,
	size_t len,
	const struct word* list,
	size_t count)
{
	for (size_t i = 0; i < count; i++) {
		if (eq_word(s, len, list[i].name, list[i].len)) {
			return 1;
		}
	}
	return 0;
}

static void emit(
	struct token* tokens,
	size_t max_tokens,
	size_t* n,
	enum highlight hl,
	size_t begin,
	size_t end)
{
	if (begin >= end || *n >= max_tokens) {
		return;
	}
	tokens[(*n)++] = (struct token){hl, begin, end};
}

typedef enum {
	M_NORMAL = 0,
	M_DQUOTE,
	M_SQUOTE,
	M_ANSI_C,
	M_DOLLAR_DQUOTE,
	M_PARAM,
	M_ARITH,
	M_CMDSUB,
	M_BACKTICK,
	M_BTQUOTED, /* backtick inside double quotes: \" \\ \$ \` allowed */
	M_HEREDOC,
	M_HEREDOC_EXPAND,
	M_TEST, /* [[ ... ]] */
} Mode;

#define STACK_MAX 32
#define HEREDOC_DELIM_MAX 64

struct bash_lexer {
	struct lexer base;
	Mode stack[STACK_MAX];
	size_t depth; /* number of modes above NORMAL */
	uint8_t pending_heredoc;
	uint8_t heredoc_strip_tabs;
	uint8_t heredoc_expand;
	char heredoc_delim[HEREDOC_DELIM_MAX];
	uint8_t heredoc_delim_len;
};

static Mode cur_mode(const struct bash_lexer* lx)
{
	if (lx->depth == 0) {
		return M_NORMAL;
	}
	return lx->stack[lx->depth - 1];
}

static void push_mode(struct bash_lexer* lx, Mode m)
{
	if (lx->depth < STACK_MAX) {
		lx->stack[lx->depth++] = m;
	}
}

static void pop_mode(struct bash_lexer* lx)
{
	if (lx->depth > 0) {
		lx->depth--;
	}
}

static void reset_state(struct bash_lexer* lx)
{
	lx->depth = 0;
	lx->pending_heredoc = 0;
	/* keep heredoc_delim/strip_tabs/expand so retokenization can
	 * recognize the end delimiter after a reset; they are only
	 * meaningful while in a heredoc state. */
}

static size_t scan_name(const uint32_t* line, size_t len, size_t i)
{
	while (i < len && is_name_char(line[i])) {
		i++;
	}
	return i;
}

static size_t
scan_assignment_name(const uint32_t* line, size_t len, size_t i)
{
	/* name or name[...] */
	if (i >= len || !is_name_start(line[i])) {
		return i;
	}
	i = scan_name(line, len, i);
	if (i < len && line[i] == U'[') {
		size_t j = i + 1;
		int depth = 1;
		while (j < len && depth > 0) {
			if (line[j] == U'[') {
				depth++;
			}
			else if (line[j] == U']') {
				depth--;
			}
			else if (line[j] == U'\\' && j + 1 < len) {
				j++;
			}
			j++;
		}
		i = j;
	}
	return i;
}

static int
is_assignment_word(const uint32_t* line, size_t begin, size_t end)
{
	size_t i = begin;
	if (i >= end || !is_name_start(line[i])) {
		return 0;
	}
	i = scan_assignment_name(line, end, i);
	if (i < end && (line[i] == U'+') && i + 1 < end &&
		line[i + 1] == U'=')
	{
		return 1;
	}
	return i < end && line[i] == U'=';
}

static int is_comment_start(const uint32_t* line, size_t i)
{
	if (i >= 1 && line[i - 1] == U'$') {
		/* not a comment in $# / ${#} handled elsewhere, but be safe */
	}
	if (i == 0) {
		return 1;
	}
	uint32_t p = line[i - 1];
	return u32_isspace(p) || p == U';' || p == U'&' || p == U'|' ||
		p == U'(' || p == U')' || p == U'{' || p == U'\n' ||
		p == U'<' || p == U'>';
}

static int is_operator_char(uint32_t c)
{
	return c == U'|' || c == U'&' || c == U';' || c == U'<' ||
		c == U'>' || c == U'(' || c == U')' || c == U'!' ||
		c == U'=' || c == U'+' || c == U'-' || c == U'*' ||
		c == U'/' || c == U'%' || c == U'?' || c == U':' ||
		c == U'~' || c == U'^' || c == U',';
}

static size_t scan_number(const uint32_t* line, size_t len, size_t i)
{
	size_t start = i;
	if (i + 2 < len && line[i] == U'0' &&
		(line[i + 1] == U'x' || line[i + 1] == U'X'))
	{
		i += 2;
		while (i < len &&
			   ((line[i] >= U'0' && line[i] <= U'9') ||
				(line[i] >= U'a' && line[i] <= U'f') ||
				(line[i] >= U'A' && line[i] <= U'F') ||
				line[i] == U'_'))
		{
			i++;
		}
		return i > start + 2 ? i : start + 1;
	}
	if (i + 2 < len && line[i] == U'0' &&
		(line[i + 1] == U'b' || line[i + 1] == U'B'))
	{
		i += 2;
		while (
			i < len &&
			(line[i] == U'0' || line[i] == U'1' || line[i] == U'_'))
		{
			i++;
		}
		return i > start + 2 ? i : start + 1;
	}
	while (i < len && (u32_isdigit(line[i]) || line[i] == U'_')) {
		i++;
	}
	/* base#value */
	if (i < len && line[i] == U'#' && i > start) {
		i++;
		while (i < len && (u32_isalnum(line[i]) || line[i] == U'_')) {
			i++;
		}
	}
	return i;
}

static int is_test_op(const uint32_t* s, size_t len)
{
	static const char* ops[] = {
		"-eq", "-ne", "-lt", "-le", "-gt", "-ge", "-nt", "-ot", "-ef",
		"-a",  "-b",  "-c",	 "-d",	"-e",  "-f",  "-g",	 "-h",	"-k",
		"-p",  "-r",  "-s",	 "-t",	"-u",  "-w",  "-x",	 "-G",	"-L",
		"-N",  "-O",  "-S",	 "-z",	"-n",  "-o",  "-v",	 "-R",
	};
	for (size_t i = 0; i < ARRAY_SIZE(ops); i++) {
		size_t n = strlen(ops[i]);
		if (len == n) {
			size_t j = 0;
			for (; j < n; j++) {
				if (s[j] != (unsigned char)ops[i][j]) {
					break;
				}
			}
			if (j == n) {
				return 1;
			}
		}
	}
	return 0;
}

static void lex_dollar(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	size_t begin = *i; /* points at '$' */
	(*i)++;
	if (*i >= len) {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, *i);
		return;
	}

	uint32_t c = line[*i];

	/* $'...' ANSI-C quoting */
	if (c == U'\'') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, *i + 1);
		*i += 1;
		push_mode(lx, M_ANSI_C);
		return;
	}
	/* $"..." locale quoting */
	if (c == U'"') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, *i + 1);
		*i += 1;
		push_mode(lx, M_DOLLAR_DQUOTE);
		return;
	}
	/* $(( arithmetic )) or $( command sub ) */
	if (c == U'(') {
		if (*i + 1 < len && line[*i + 1] == U'(') {
			emit(
				tokens, max_tokens, n, HL_PUNCTUATION, begin, *i + 2);
			*i += 2;
			push_mode(lx, M_ARITH);
			return;
		}
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, *i + 1);
		*i += 1;
		push_mode(lx, M_CMDSUB);
		return;
	}
	/* ${ parameter } */
	if (c == U'{') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, *i + 1);
		*i += 1;
		push_mode(lx, M_PARAM);
		/* handle ${#name} / ${!name} */
		if (*i < len && (line[*i] == U'#' || line[*i] == U'!')) {
			/* '#' can be operator or length prefix; treat as prefix when
			 * followed by name/special param and not '}'/'#...' op case */
			size_t j = *i + 1;
			if (j < len &&
				(is_name_start(line[j]) ||
				 is_special_param(line[j]) || line[j] == U'{'))
			{
				emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + 1);
				(*i)++;
			}
		}
		return;
	}
	/* special params */
	if (is_special_param(c) || (c >= U'1' && c <= U'9')) {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, begin + 1);
		emit(tokens, max_tokens, n, HL_CONSTANT, *i, *i + 1);
		(*i)++;
		return;
	}
	/* $name */
	if (is_name_start(c)) {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, begin, begin + 1);
		size_t name_begin = *i;
		*i = scan_name(line, len, *i);
		emit(tokens, max_tokens, n, HL_CONSTANT, name_begin, *i);
		return;
	}

	/* lone $ */
	emit(tokens, max_tokens, n, HL_NORMAL, begin, *i);
}

static void lex_dquote(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	size_t begin = *i;
	while (*i < len) {
		uint32_t c = line[*i];
		if (c == U'"') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			pop_mode(lx);
			return;
		}
		if (c == U'\\' && *i + 1 < len) {
			uint32_t nxc = line[*i + 1];
			if (nxc == U'"' || nxc == U'\\' || nxc == U'$' ||
				nxc == U'`' || nxc == U'\n')
			{
				emit(tokens, max_tokens, n, HL_STRING, begin, *i);
				emit(tokens, max_tokens, n, HL_NUMBER, *i, *i + 2);
				*i += 2;
				begin = *i;
				continue;
			}
			/* keep backslash literal */
			(*i)++;
			continue;
		}
		if (c == U'$') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			lex_dollar(lx, line, len, i, tokens, n, max_tokens);
			if (cur_mode(lx) != M_DQUOTE &&
				cur_mode(lx) != M_DOLLAR_DQUOTE)
			{
				/* entered submode; return to let main loop handle it */
				return;
			}
			begin = *i;
			continue;
		}
		if (c == U'`') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_BTQUOTED);
			return;
		}
		(*i)++;
	}
	emit(tokens, max_tokens, n, HL_STRING, begin, *i);
}

static void lex_squote(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	size_t begin = *i;
	while (*i < len) {
		if (line[*i] == U'\'') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			pop_mode(lx);
			return;
		}
		(*i)++;
	}
	emit(tokens, max_tokens, n, HL_STRING, begin, *i);
}

static void lex_ansi_c(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	size_t begin = *i;
	while (*i < len) {
		uint32_t c = line[*i];
		if (c == U'\'') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			pop_mode(lx);
			return;
		}
		if (c == U'\\' && *i + 1 < len) {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			size_t esc = 2;
			uint32_t e = line[*i + 1];
			if (e == U'x') {
				esc = 2;
				while (*i + esc < len && esc < 4 &&
					   ((line[*i + esc] >= U'0' &&
						 line[*i + esc] <= U'9') ||
						(line[*i + esc] >= U'a' &&
						 line[*i + esc] <= U'f') ||
						(line[*i + esc] >= U'A' &&
						 line[*i + esc] <= U'F')))
				{
					esc++;
				}
			}
			else if (e == U'u') {
				esc = 2;
				while (*i + esc < len && esc < 6 &&
					   ((line[*i + esc] >= U'0' &&
						 line[*i + esc] <= U'9') ||
						(line[*i + esc] >= U'a' &&
						 line[*i + esc] <= U'f') ||
						(line[*i + esc] >= U'A' &&
						 line[*i + esc] <= U'F')))
				{
					esc++;
				}
			}
			else if (e == U'U') {
				esc = 2;
				while (*i + esc < len && esc < 10 &&
					   ((line[*i + esc] >= U'0' &&
						 line[*i + esc] <= U'9') ||
						(line[*i + esc] >= U'a' &&
						 line[*i + esc] <= U'f') ||
						(line[*i + esc] >= U'A' &&
						 line[*i + esc] <= U'F')))
				{
					esc++;
				}
			}
			else if (e == U'c' && *i + 2 < len) {
				esc = 3;
			}
			else if (e >= U'0' && e <= U'7') {
				esc = 2;
				while (*i + esc < len && esc < 4 &&
					   line[*i + esc] >= U'0' &&
					   line[*i + esc] <= U'7')
				{
					esc++;
				}
			}
			emit(tokens, max_tokens, n, HL_NUMBER, *i, *i + esc);
			*i += esc;
			begin = *i;
			continue;
		}
		(*i)++;
	}
	emit(tokens, max_tokens, n, HL_STRING, begin, *i);
}

static void lex_param(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	while (*i < len) {
		uint32_t c = line[*i];
		if (c == U'}') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			pop_mode(lx);
			return;
		}
		if (c == U'$') {
			lex_dollar(lx, line, len, i, tokens, n, max_tokens);
			if (cur_mode(lx) != M_PARAM) {
				return;
			}
			continue;
		}
		if (c == U'\\' && *i + 1 < len) {
			emit(tokens, max_tokens, n, HL_NUMBER, *i, *i + 2);
			*i += 2;
			continue;
		}
		if (c == U'"') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_DQUOTE);
			return;
		}
		if (c == U'\'') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_SQUOTE);
			return;
		}
		if (c == U'`') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_BACKTICK);
			return;
		}
		/* operators inside ${} */
		if (c == U':' || c == U'-' || c == U'+' || c == U'=' ||
			c == U'?' || c == U'#' || c == U'%' || c == U'/' ||
			c == U'^' || c == U',' || c == U'@' || c == U'!' ||
			c == U'[' || c == U']')
		{
			size_t op = 1;
			if (*i + 1 < len) {
				uint32_t d = line[*i + 1];
				if ((c == U':' &&
					 (d == U'-' || d == U'=' || d == U'?' ||
					  d == U'+')) ||
					(c == U'#' && d == U'#') ||
					(c == U'%' && d == U'%') ||
					(c == U'/' && d == U'/') ||
					(c == U'^' && d == U'^') ||
					(c == U',' && d == U','))
				{
					op = 2;
				}
			}
			emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + op);
			*i += op;
			continue;
		}
		if (u32_isdigit(c)) {
			size_t b = *i;
			while (*i < len && u32_isdigit(line[*i])) {
				(*i)++;
			}
			emit(tokens, max_tokens, n, HL_NUMBER, b, *i);
			continue;
		}
		if (is_name_start(c)) {
			size_t b = *i;
			*i = scan_name(line, len, *i);
			emit(tokens, max_tokens, n, HL_CONSTANT, b, *i);
			continue;
		}
		/* default */
		emit(tokens, max_tokens, n, HL_NORMAL, *i, *i + 1);
		(*i)++;
	}
}

static void lex_arith(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	while (*i < len) {
		uint32_t c = line[*i];
		if (u32_isspace(c)) {
			(*i)++;
			continue;
		}
		/* end )) */
		if (c == U')' && *i + 1 < len && line[*i + 1] == U')') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 2);
			*i += 2;
			pop_mode(lx);
			return;
		}
		if (c == U'$') {
			lex_dollar(lx, line, len, i, tokens, n, max_tokens);
			if (cur_mode(lx) != M_ARITH) {
				return;
			}
			continue;
		}
		if (c == U'(' || c == U')') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			continue;
		}
		if (u32_isdigit(c)) {
			size_t b = *i;
			*i = scan_number(line, len, *i);
			emit(tokens, max_tokens, n, HL_NUMBER, b, *i);
			continue;
		}
		if (is_name_start(c)) {
			size_t b = *i;
			*i = scan_name(line, len, *i);
			emit(tokens, max_tokens, n, HL_NORMAL, b, *i);
			continue;
		}
		/* operators */
		{
			size_t op = 1;
			uint32_t d = (*i + 1 < len) ? line[*i + 1] : 0;
			uint32_t e = (*i + 2 < len) ? line[*i + 2] : 0;
			if ((c == U'<' && d == U'<' && e == U'=') ||
				(c == U'>' && d == U'>' && e == U'='))
			{
				op = 3;
			}
			else if (
				(c == U'<' && d == U'<') ||
				(c == U'>' && d == U'>') ||
				(c == U'<' && d == U'=') ||
				(c == U'>' && d == U'=') ||
				(c == U'=' && d == U'=') ||
				(c == U'!' && d == U'=') ||
				(c == U'&' && d == U'&') ||
				(c == U'|' && d == U'|') ||
				(c == U'+' && d == U'+') ||
				(c == U'-' && d == U'-') ||
				(c == U'*' && d == U'*') ||
				(c == U'+' && d == U'=') ||
				(c == U'-' && d == U'=') ||
				(c == U'*' && d == U'=') ||
				(c == U'/' && d == U'=') ||
				(c == U'%' && d == U'=') ||
				(c == U'&' && d == U'=') ||
				(c == U'|' && d == U'=') || (c == U'^' && d == U'='))
			{
				op = 2;
			}
			if (is_operator_char(c) || c == U'?' || c == U':' ||
				c == U'~' || c == U'!' || c == U'<' || c == U'>')
			{
				emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + op);
				*i += op;
				continue;
			}
		}
		emit(tokens, max_tokens, n, HL_NORMAL, *i, *i + 1);
		(*i)++;
	}
}

static int line_is_heredoc_end(
	const struct bash_lexer* lx, const uint32_t* line, size_t len)
{
	size_t i = 0;
	if (lx->heredoc_strip_tabs) {
		while (i < len && line[i] == U'\t') {
			i++;
		}
	}
	if (lx->heredoc_delim_len == 0) {
		return 0;
	}
	if (i + lx->heredoc_delim_len > len) {
		/* allow trailing spaces? bash allows exact delimiter line; be lenient */
	}
	for (size_t j = 0; j < lx->heredoc_delim_len; j++) {
		if (i + j >= len ||
			line[i + j] != (unsigned char)lx->heredoc_delim[j])
		{
			return 0;
		}
	}
	size_t end = i + lx->heredoc_delim_len;
	/* allow only trailing whitespace */
	while (end < len) {
		if (line[end] != U' ' && line[end] != U'\t' &&
			line[end] != U'\r')
		{
			return 0;
		}
		end++;
	}
	return 1;
}

static void lex_heredoc(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	if (*i == 0 && line_is_heredoc_end(lx, line, len)) {
		emit(tokens, max_tokens, n, HL_KEYWORD, 0, len);
		*i = len;
		lx->heredoc_delim_len = 0;
		lx->heredoc_delim[0] = '\0';
		lx->pending_heredoc = 0;
		lx->heredoc_expand = 0;
		lx->heredoc_strip_tabs = 0;
		pop_mode(lx);
		return;
	}

	/* no expansion heredoc */
	if (cur_mode(lx) == M_HEREDOC) {
		if (*i < len) {
			emit(tokens, max_tokens, n, HL_STRING, *i, len);
			*i = len;
		}
		return;
	}

	/* expanding heredoc: highlight $ and ` and \ */
	size_t begin = *i;
	while (*i < len) {
		uint32_t c = line[*i];
		if (c == U'\\' && *i + 1 < len) {
			uint32_t nx = line[*i + 1];
			if (nx == U'$' || nx == U'`' || nx == U'\\') {
				emit(tokens, max_tokens, n, HL_STRING, begin, *i);
				emit(tokens, max_tokens, n, HL_NUMBER, *i, *i + 2);
				*i += 2;
				begin = *i;
				continue;
			}
		}
		if (c == U'$') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			lex_dollar(lx, line, len, i, tokens, n, max_tokens);
			if (cur_mode(lx) != M_HEREDOC_EXPAND) {
				return;
			}
			begin = *i;
			continue;
		}
		if (c == U'`') {
			emit(tokens, max_tokens, n, HL_STRING, begin, *i);
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_BACKTICK);
			return;
		}
		(*i)++;
	}
	if (begin < len) {
		emit(tokens, max_tokens, n, HL_STRING, begin, len);
	}
}

static void parse_heredoc_delim(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i)
{
	/* i points after << or <<-; caller sets strip_tabs */
	int strip_tabs = lx->heredoc_strip_tabs;
	lx->heredoc_strip_tabs = strip_tabs;
	lx->heredoc_expand = 1;
	lx->heredoc_delim_len = 0;
	lx->heredoc_delim[0] = '\0';

	while (*i < len && (line[*i] == U' ' || line[*i] == U'\t')) {
		(*i)++;
	}
	if (*i >= len) {
		lx->pending_heredoc = 0;
		return;
	}

	uint32_t q = line[*i];
	if (q == U'\'' || q == U'"') {
		lx->heredoc_expand = 0;
		(*i)++;
		while (*i < len && line[*i] != q &&
			   lx->heredoc_delim_len < HEREDOC_DELIM_MAX - 1)
		{
			if (line[*i] < 128) {
				lx->heredoc_delim[lx->heredoc_delim_len++] =
					(char)line[*i];
			}
			(*i)++;
		}
		if (*i < len && line[*i] == q) {
			(*i)++;
		}
	}
	else if (q == U'\\') {
		lx->heredoc_expand = 0;
		(*i)++;
		while (*i < len && !u32_isspace(line[*i]) &&
			   line[*i] != U';' && line[*i] != U'&' &&
			   line[*i] != U'|' && line[*i] != U'<' &&
			   line[*i] != U'>' && line[*i] != U')' &&
			   line[*i] != U'(' &&
			   lx->heredoc_delim_len < HEREDOC_DELIM_MAX - 1)
		{
			if (line[*i] == U'\\' && *i + 1 < len) {
				(*i)++;
			}
			if (line[*i] < 128) {
				lx->heredoc_delim[lx->heredoc_delim_len++] =
					(char)line[*i];
			}
			(*i)++;
		}
	}
	else {
		while (*i < len && !u32_isspace(line[*i]) &&
			   line[*i] != U';' && line[*i] != U'&' &&
			   line[*i] != U'|' && line[*i] != U'<' &&
			   line[*i] != U'>' && line[*i] != U')' &&
			   line[*i] != U'(' &&
			   lx->heredoc_delim_len < HEREDOC_DELIM_MAX - 1)
		{
			uint32_t c = line[*i];
			if (c == U'\'' || c == U'"' || c == U'\\') {
				lx->heredoc_expand = 0;
				if (c == U'\\' && *i + 1 < len) {
					(*i)++;
					c = line[*i];
				}
				else if (c == U'\'' || c == U'"') {
					uint32_t quote = c;
					(*i)++;
					while (*i < len && line[*i] != quote &&
						   lx->heredoc_delim_len <
							   HEREDOC_DELIM_MAX - 1)
					{
						if (line[*i] < 128) {
							lx->heredoc_delim
								[lx->heredoc_delim_len++] =
								(char)line[*i];
						}
						(*i)++;
					}
					if (*i < len && line[*i] == quote) {
						(*i)++;
					}
					continue;
				}
			}
			if (c < 128) {
				lx->heredoc_delim[lx->heredoc_delim_len++] = (char)c;
			}
			(*i)++;
		}
	}
	lx->heredoc_delim[lx->heredoc_delim_len] = '\0';
	lx->pending_heredoc = (lx->heredoc_delim_len > 0);
}

static void lex_normal(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens,
	int* cmdpos);

static void lex_cmdsub(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	int cmdpos = 1;
	while (*i < len) {
		uint32_t c = line[*i];
		if (u32_isspace(c)) {
			if (c == U'\n') {
				cmdpos = 1;
			}
			(*i)++;
			continue;
		}
		if (c == U')') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			pop_mode(lx);
			return;
		}
		lex_normal(lx, line, len, i, tokens, n, max_tokens, &cmdpos);
		if (cur_mode(lx) != M_CMDSUB) {
			return;
		}
	}
}

static void lex_test(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens)
{
	while (*i < len) {
		uint32_t c = line[*i];
		if (u32_isspace(c)) {
			(*i)++;
			continue;
		}
		/* ]] end */
		if (c == U']' && *i + 1 < len && line[*i + 1] == U']') {
			emit(tokens, max_tokens, n, HL_KEYWORD, *i, *i + 2);
			*i += 2;
			pop_mode(lx);
			return;
		}
		/* comments inside [[ ]] are unusual but # can appear */
		if (c == U'#' && is_comment_start(line, *i)) {
			emit(tokens, max_tokens, n, HL_COMMENT, *i, len);
			*i = len;
			return;
		}
		if (c == U'$') {
			lex_dollar(lx, line, len, i, tokens, n, max_tokens);
			if (cur_mode(lx) != M_TEST) {
				return;
			}
			continue;
		}
		if (c == U'"') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_DQUOTE);
			return;
		}
		if (c == U'\'') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			push_mode(lx, M_SQUOTE);
			return;
		}
		if (c == U'(' || c == U')') {
			emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
			(*i)++;
			continue;
		}
		/* operators */
		if (c == U'&' && *i + 1 < len && line[*i + 1] == U'&') {
			emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + 2);
			*i += 2;
			continue;
		}
		if (c == U'|' && *i + 1 < len && line[*i + 1] == U'|') {
			emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + 2);
			*i += 2;
			continue;
		}
		if (c == U'=' || c == U'!' || c == U'<' || c == U'>') {
			size_t op = 1;
			if (*i + 1 < len &&
				(line[*i + 1] == U'=' || line[*i + 1] == U'~'))
			{
				op = 2;
			}
			emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + op);
			*i += op;
			continue;
		}
		/* words / test ops */
		if (is_name_start(c) || c == U'-' || c == U'.' || c == U'/' ||
			u32_isdigit(c) || c == U'_')
		{
			size_t b = *i;
			/* test operators like -f, -eq */
			if (c == U'-' && *i + 1 < len &&
				u32_isalpha(line[*i + 1]))
			{
				*i += 2;
				while (*i < len && u32_isalpha(line[*i])) {
					(*i)++;
				}
				if (is_test_op(line + b, *i - b)) {
					emit(tokens, max_tokens, n, HL_OPERATOR, b, *i);
					continue;
				}
				emit(tokens, max_tokens, n, HL_NORMAL, b, *i);
				continue;
			}
			/* normal word/token inside [[ ]] */
			while (*i < len && !u32_isspace(line[*i]) &&
				   line[*i] != U']' && line[*i] != U'(' &&
				   line[*i] != U')' && line[*i] != U'&' &&
				   line[*i] != U'|' && line[*i] != U'"' &&
				   line[*i] != U'\'' && line[*i] != U'$' &&
				   line[*i] != U'<' && line[*i] != U'>' &&
				   line[*i] != U'!')
			{
				(*i)++;
			}
			if (*i == b) {
				emit(tokens, max_tokens, n, HL_NORMAL, b, b + 1);
				(*i)++;
			}
			else {
				/* could be == != */
				emit(tokens, max_tokens, n, HL_NORMAL, b, *i);
			}
			continue;
		}
		emit(tokens, max_tokens, n, HL_NORMAL, *i, *i + 1);
		(*i)++;
	}
}

static void lex_normal(
	struct bash_lexer* lx,
	const uint32_t* line,
	size_t len,
	size_t* i,
	struct token* tokens,
	size_t* n,
	size_t max_tokens,
	int* cmdpos)
{
	uint32_t c = line[*i];

	/* comment */
	if (c == U'#' && is_comment_start(line, *i)) {
		emit(tokens, max_tokens, n, HL_COMMENT, *i, len);
		*i = len;
		return;
	}

	/* newlines */
	if (c == U'\n') {
		(*i)++;
		*cmdpos = 1;
		return;
	}

	if (u32_isspace(c)) {
		(*i)++;
		return;
	}

	/* line continuation backslash */
	if (c == U'\\' && *i + 1 < len) {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 2);
		*i += 2;
		return;
	}
	if (c == U'\\') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
		(*i)++;
		return;
	}

	/* quotes */
	if (c == U'\'') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
		(*i)++;
		push_mode(lx, M_SQUOTE);
		*cmdpos = 0;
		return;
	}
	if (c == U'"') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
		(*i)++;
		push_mode(lx, M_DQUOTE);
		*cmdpos = 0;
		return;
	}
	if (c == U'`') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
		(*i)++;
		push_mode(lx, M_BACKTICK);
		*cmdpos = 0;
		return;
	}

	/* $ expansions */
	if (c == U'$') {
		lex_dollar(lx, line, len, i, tokens, n, max_tokens);
		*cmdpos = 0;
		return;
	}

	/* [[ */
	if (c == U'[' && *i + 1 < len && line[*i + 1] == U'[') {
		emit(tokens, max_tokens, n, HL_KEYWORD, *i, *i + 2);
		*i += 2;
		push_mode(lx, M_TEST);
		*cmdpos = 0;
		return;
	}
	/* ]] (should be handled in test mode, but be safe) */
	if (c == U']' && *i + 1 < len && line[*i + 1] == U']') {
		emit(tokens, max_tokens, n, HL_KEYWORD, *i, *i + 2);
		*i += 2;
		return;
	}

	/* (( arithmetic command )) */
	if (c == U'(' && *i + 1 < len && line[*i + 1] == U'(') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 2);
		*i += 2;
		push_mode(lx, M_ARITH);
		*cmdpos = 0;
		return;
	}

	/* operators / punctuation */
	if (c == U'#') {
		/* comment start was checked above; here it's literal-ish */
		emit(tokens, max_tokens, n, HL_NORMAL, *i, *i + 1);
		(*i)++;
		*cmdpos = 0;
		return;
	}

	/* redirections and operators */
	if (c == U'<' || c == U'>') {
		size_t b = *i;
		size_t op = 1;
		uint32_t d = (*i + 1 < len) ? line[*i + 1] : 0;
		uint32_t e = (*i + 2 < len) ? line[*i + 2] : 0;
		if (c == U'<' && d == U'<' && e == U'-') {
			op = 3;
		}
		else if (c == U'<' && d == U'<' && e == U'<') {
			op = 3;
		}
		else if (c == U'<' && d == U'<') {
			op = 2;
		}
		else if (c == U'<' && d == U'>') {
			op = 2;
		}
		else if (c == U'<' && d == U'&') {
			op = 2;
		}
		else if (c == U'>' && d == U'>') {
			op = 2;
		}
		else if (c == U'>' && d == U'&') {
			op = 2;
		}
		else if (c == U'>' && d == U'|') {
			op = 2;
		}
		else if (c == U'&' && d == U'>') {
			op = 2; /* handled below but safe */
		}

		/* handle &> &>> */
		emit(tokens, max_tokens, n, HL_OPERATOR, b, b + op);

		/* heredoc */
		if (c == U'<' && op >= 2 && line[b + 1] == U'<' &&
			(op == 2 || (op == 3 && line[b + 2] == U'-')))
		{
			lx->heredoc_strip_tabs = (op == 3);
			*i = b + op;
			parse_heredoc_delim(lx, line, len, i);
			*cmdpos = 1;
			return;
		}

		*i = b + op;
		*cmdpos = 0;
		return;
	}

	if (c == U'&' || c == U'|') {
		size_t b = *i;
		size_t op = 1;
		uint32_t d = (*i + 1 < len) ? line[*i + 1] : 0;
		if ((c == U'&' && d == U'&') || (c == U'|' && d == U'|') ||
			(c == U'|' && d == U'&') || (c == U'&' && d == U'>'))
		{
			op = 2;
			if (c == U'&' && d == U'>' && *i + 2 < len &&
				line[*i + 2] == U'>')
			{
				op = 3; /* not standard but harmless */
			}
		}
		emit(tokens, max_tokens, n, HL_OPERATOR, b, b + op);
		*i = b + op;
		*cmdpos = 1;
		return;
	}

	if (c == U';') {
		size_t op = (*i + 1 < len && line[*i + 1] == U';') ? 2 : 1;
		emit(tokens, max_tokens, n, HL_OPERATOR, *i, *i + op);
		*i += op;
		*cmdpos = 1;
		return;
	}

	if (c == U'(' || c == U')' || c == U'{' || c == U'}') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
		/* ) or } may end command but also be arg; keep simple */
		if (c == U'(' || c == U'{') {
			*cmdpos = 1;
		}
		(*i)++;
		return;
	}

	if (c == U'[' || c == U']') {
		emit(tokens, max_tokens, n, HL_PUNCTUATION, *i, *i + 1);
		(*i)++;
		*cmdpos = 0;
		return;
	}

	/* numbers (fd redirection like 2> handled by not consuming here; numbers as words) */
	if (u32_isdigit(c)) {
		size_t b = *i;
		while (*i < len && u32_isdigit(line[*i])) {
			(*i)++;
		}
		/* if followed by > or < it's fd number */
		if (*i < len && (line[*i] == U'>' || line[*i] == U'<')) {
			emit(tokens, max_tokens, n, HL_NUMBER, b, *i);
			*cmdpos = 0;
			return;
		}
		emit(tokens, max_tokens, n, HL_NUMBER, b, *i);
		*cmdpos = 0;
		return;
	}

	/* words / commands / assignments */
	if (is_name_start(c) || c == U'_' || c == U'.' || c == U'/' ||
		c == U'-' || c == U'+' || c == U'=' || c == U'@' ||
		c == U'%' || c == U':' || c == U',' || c == U'~' ||
		c == U'^' || c == U'?' || c == U'*')
	{
		size_t b = *i;
		/* consume a shell word (until unquoted delimiter) */
		while (*i < len) {
			uint32_t wc = line[*i];
			if (u32_isspace(wc)) {
				break;
			}
			if (wc == U'|' || wc == U'&' || wc == U';' ||
				wc == U'(' || wc == U')' || wc == U'<' || wc == U'>')
			{
				break;
			}
			if (wc == U'"' || wc == U'\'' || wc == U'`') {
				break;
			}
			if (wc == U'$') {
				break;
			}
			if (wc == U'\\' && *i + 1 < len) {
				/* keep escape as part of word */
				*i += 2;
				continue;
			}
			if (wc == U'#' && *i > b) {
				/* # inside word is not comment start */
			}
			if (wc == U'#' && *i == b && !is_comment_start(line, *i))
			{
				/* fallthrough as normal char */
			}
			(*i)++;
		}

		if (*i == b) {
			/* fallback */
			emit(tokens, max_tokens, n, HL_NORMAL, *i, *i + 1);
			(*i)++;
			*cmdpos = 0;
			return;
		}

		/* classify */
		enum highlight hl = HL_NORMAL;
		int assignment = is_assignment_word(line, b, *i);

		if (assignment) {
			size_t eq = b;
			while (eq < *i && line[eq] != U'=') {
				if (line[eq] == U'+' && eq + 1 < *i &&
					line[eq + 1] == U'=')
				{
					break;
				}
				eq++;
			}
			emit(tokens, max_tokens, n, HL_FUNCTION, b, eq);
			size_t op_len = (eq < *i && line[eq] == U'+') ? 2 : 1;
			size_t op_end = eq + op_len;
			if (op_end > *i) {
				op_end = *i;
			}
			emit(tokens, max_tokens, n, HL_OPERATOR, eq, op_end);
			if (op_end < *i) {
				emit(tokens, max_tokens, n, HL_NORMAL, op_end, *i);
			}
			/* allow `FOO=bar cmd ...` by keeping cmdpos */
			*cmdpos = 1;
			return;
		}

		/* keyword / builtin / command / function name */
		if (find_keyword(line + b, *i - b, &hl)) {
			/* ok */
		}
		else if (in_word_list(
					 line + b, *i - b, BASH_BUILTINS, BUILTIN_COUNT))
		{
			hl = HL_POSIX;
		}
		else if (in_word_list(
					 line + b, *i - b, BASH_COMMON_CMDS, CMD_COUNT))
		{
			hl = HL_LIB_FUNCTION;
		}
		else if (*cmdpos) {
			/* command position: check for function decl like name() */
			size_t j = *i;
			while (j < len && (line[j] == U' ' || line[j] == U'\t')) {
				j++;
			}
			if (j < len && line[j] == U'(') {
				hl = HL_FUNCTION;
			}
			else {
				/* could be external command; leave normal */
				hl = HL_NORMAL;
			}
		}
		else {
			/* check for -flags */
			if (line[b] == U'-' && *i - b > 1) {
				hl = HL_TYPE;
			}
			else {
				hl = HL_NORMAL;
			}
		}

		emit(tokens, max_tokens, n, hl, b, *i);
		*cmdpos = 0;
		return;
	}

	/* fallback */
	emit(tokens, max_tokens, n, HL_NORMAL, *i, *i + 1);
	(*i)++;
	*cmdpos = 0;
}

static size_t bash_tokenize_line(
	struct lexer* lexer,
	const uint32_t* line,
	size_t len,
	struct token* tokens,
	size_t max_tokens,
	enum lex_state state_in,
	enum lex_state* state_out)
{
	struct bash_lexer* lx = (struct bash_lexer*)lexer;
	size_t n = 0;
	size_t i = 0;

	/* restore mode from incoming state */
	lx->depth = 0;
	switch (state_in) {
	case LEX_STATE_BASH_DQUOTE:
		push_mode(lx, M_DQUOTE);
		break;
	case LEX_STATE_BASH_SQUOTE:
		push_mode(lx, M_SQUOTE);
		break;
	case LEX_STATE_BASH_ANSI_C:
		push_mode(lx, M_ANSI_C);
		break;
	case LEX_STATE_BASH_PARAM:
		push_mode(lx, M_PARAM);
		break;
	case LEX_STATE_BASH_ARITH:
		push_mode(lx, M_ARITH);
		break;
	case LEX_STATE_BASH_CMDSUB:
		push_mode(lx, M_CMDSUB);
		break;
	case LEX_STATE_BASH_BACKTICK:
		push_mode(lx, M_BACKTICK);
		break;
	case LEX_STATE_BASH_HEREDOC:
		push_mode(lx, M_HEREDOC_EXPAND);
		break;
	case LEX_STATE_BASH_HEREDOC_NOEXPAND:
		push_mode(lx, M_HEREDOC);
		break;
	case LEX_STATE_BASH_TEST:
		push_mode(lx, M_TEST);
		break;
	case LEX_STATE_STRING:
		push_mode(lx, M_DQUOTE);
		break;
	case LEX_STATE_CHAR:
		push_mode(lx, M_SQUOTE);
		break;
	default:
		break;
	}

	/* If we are in a heredoc, handle whole line */
	if (cur_mode(lx) == M_HEREDOC || cur_mode(lx) == M_HEREDOC_EXPAND)
	{
		lex_heredoc(lx, line, len, &i, tokens, &n, max_tokens);
		/* heredoc may have pushed a submode (e.g. $( in heredoc) */
	}

	int cmdpos =
		(cur_mode(lx) == M_NORMAL || cur_mode(lx) == M_CMDSUB) ? 1
															   : 0;

	while (i < len && n < max_tokens) {
		Mode m = cur_mode(lx);
		switch (m) {
		case M_DQUOTE:
		case M_DOLLAR_DQUOTE:
			lex_dquote(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_SQUOTE:
			lex_squote(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_ANSI_C:
			lex_ansi_c(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_PARAM:
			lex_param(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_ARITH:
			lex_arith(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_CMDSUB:
			lex_cmdsub(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_BACKTICK:
		case M_BTQUOTED:
			/* try simple backtick lex: handle escapes/$/end, else fall back */
			{
				uint32_t c = line[i];
				if (c == U'`') {
					emit(
						tokens,
						max_tokens,
						&n,
						HL_PUNCTUATION,
						i,
						i + 1);
					i++;
					pop_mode(lx);
					break;
				}
				if (c == U'\\' && i + 1 < len) {
					uint32_t nx = line[i + 1];
					if (nx == U'`' || nx == U'\\' || nx == U'$' ||
						(m == M_BTQUOTED && nx == U'"'))
					{
						emit(
							tokens,
							max_tokens,
							&n,
							HL_NUMBER,
							i,
							i + 2);
						i += 2;
						break;
					}
				}
				if (c == U'$') {
					lex_dollar(
						lx, line, len, &i, tokens, &n, max_tokens);
					break;
				}
				/* normal-ish content inside backticks */
				int bt_cmdpos = 1;
				lex_normal(
					lx,
					line,
					len,
					&i,
					tokens,
					&n,
					max_tokens,
					&bt_cmdpos);
			}
			break;
		case M_HEREDOC:
		case M_HEREDOC_EXPAND:
			lex_heredoc(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_TEST:
			lex_test(lx, line, len, &i, tokens, &n, max_tokens);
			break;
		case M_NORMAL:
		default:
			lex_normal(
				lx, line, len, &i, tokens, &n, max_tokens, &cmdpos);
			break;
		}
	}

	/* if a heredoc was started on this line, enter it for next line */
	if (lx->pending_heredoc && cur_mode(lx) == M_NORMAL &&
		lx->depth == 0)
	{
		push_mode(
			lx, lx->heredoc_expand ? M_HEREDOC_EXPAND : M_HEREDOC);
		lx->pending_heredoc = 0;
	}

	/* map mode to state_out */
	if (state_out) {
		switch (cur_mode(lx)) {
		case M_DQUOTE:
		case M_DOLLAR_DQUOTE:
			*state_out = LEX_STATE_BASH_DQUOTE;
			break;
		case M_SQUOTE:
			*state_out = LEX_STATE_BASH_SQUOTE;
			break;
		case M_ANSI_C:
			*state_out = LEX_STATE_BASH_ANSI_C;
			break;
		case M_PARAM:
			*state_out = LEX_STATE_BASH_PARAM;
			break;
		case M_ARITH:
			*state_out = LEX_STATE_BASH_ARITH;
			break;
		case M_CMDSUB:
			*state_out = LEX_STATE_BASH_CMDSUB;
			break;
		case M_BACKTICK:
		case M_BTQUOTED:
			*state_out = LEX_STATE_BASH_BACKTICK;
			break;
		case M_HEREDOC_EXPAND:
			*state_out = LEX_STATE_BASH_HEREDOC;
			break;
		case M_HEREDOC:
			*state_out = LEX_STATE_BASH_HEREDOC_NOEXPAND;
			break;
		case M_TEST:
			*state_out = LEX_STATE_BASH_TEST;
			break;
		default:
			*state_out = LEX_STATE_NORMAL;
			break;
		}
	}

	return n;
}

static void bash_prepare_resume(
	struct lexer* lexer,
	enum lex_state state_in,
	const uint32_t* anchor_line,
	size_t anchor_len)
{
	struct bash_lexer* lx = (struct bash_lexer*)lexer;
	if (!anchor_line || anchor_len == 0) {
		return;
	}
	if (state_in != LEX_STATE_BASH_HEREDOC &&
		state_in != LEX_STATE_BASH_HEREDOC_NOEXPAND)
	{
		return;
	}

	/* Re-scan anchor line to recover heredoc delimiter hidden state. */
	reset_state(lx);
	lx->pending_heredoc = 0;
	lx->heredoc_delim_len = 0;
	lx->heredoc_delim[0] = '\0';

	for (size_t i = 0; i < anchor_len; i++) {
		uint32_t c = anchor_line[i];
		if (c == U'#') {
			/* comment starts only at token boundary; simple heuristic */
			if (i == 0 || u32_isspace(anchor_line[i - 1]) ||
				anchor_line[i - 1] == U';' ||
				anchor_line[i - 1] == U'&' ||
				anchor_line[i - 1] == U'|' ||
				anchor_line[i - 1] == U'(' ||
				anchor_line[i - 1] == U')' ||
				anchor_line[i - 1] == U'<' ||
				anchor_line[i - 1] == U'>')
			{
				break;
			}
		}
		if (c == U'\'') {
			i++;
			while (i < anchor_len && anchor_line[i] != U'\'') {
				i++;
			}
			continue;
		}
		if (c == U'"') {
			i++;
			while (i < anchor_len && anchor_line[i] != U'"') {
				if (anchor_line[i] == U'\\' && i + 1 < anchor_len) {
					i++;
				}
				i++;
			}
			continue;
		}
		if (c == U'<' && i + 1 < anchor_len &&
			anchor_line[i + 1] == U'<')
		{
			size_t op = 2;
			if (i + 2 < anchor_len && anchor_line[i + 2] == U'-') {
				op = 3;
			}
			lx->heredoc_strip_tabs = (op == 3);
			size_t j = i + op;
			parse_heredoc_delim(lx, anchor_line, anchor_len, &j);
			i = (j > 0) ? j - 1 : i + op - 1;
			continue;
		}
	}

	/* ensure expand flag matches state */
	if (state_in == LEX_STATE_BASH_HEREDOC_NOEXPAND) {
		lx->heredoc_expand = 0;
	}
	else if (state_in == LEX_STATE_BASH_HEREDOC) {
		/* keep parsed value; default to expand */
		if (lx->heredoc_delim_len == 0) {
			lx->heredoc_expand = 1;
		}
	}
}

static void bash_reset(struct lexer* lexer)
{
	struct bash_lexer* lx = (struct bash_lexer*)lexer;
	reset_state(lx);
}

static void bash_destroy(struct lexer* lexer)
{
	free(lexer);
}

struct lexer* bash_create_lexer(void)
{
	struct bash_lexer* lx = calloc(1, sizeof(*lx));
	if (!lx) {
		return NULL;
	}
	lx->base.tokenize_line = bash_tokenize_line;
	lx->base.destroy = bash_destroy;
	lx->base.reset = bash_reset;
	lx->base.prepare_resume = bash_prepare_resume;
	reset_state(lx);
	return &lx->base;
}

static const struct language_rules bash_rules = {
	.pairs = BASH_PAIRS,
	.pair_count = ARRAY_SIZE(BASH_PAIRS),
	.comment_fmt = comment_fmt,
	.auto_indent = 1,
	.is_word_char = is_bash_word_char,
};

static const struct language_plugin bash_plugin = {
	.name = "bash",
	.extensions = extensions,
	.extension_count = ARRAY_SIZE(extensions),
	.reserved_filenames = reserved_filenames,
	.reserved_filename_count = ARRAY_SIZE(reserved_filenames),
	.create_lexer = bash_create_lexer,
	.rules = &bash_rules,
};

const struct language_plugin* plugin_init(void)
{
	return &bash_plugin;
}
