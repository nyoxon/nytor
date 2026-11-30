// Plugin: Python syntax highlighting lexer
#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>

#include "plugins/plugin.h"

struct python_lexer {
	struct lexer base;
	uint32_t quote;
	int triple;
	int raw;
};

static const char* const extensions[] = { 
	".py", 
	".pyw", 
	".pyi" 
};

static const char comment_fmt[] = "#";

static const struct pair pairs[] = {
	{'(', ')', 1, 1}, 
	{'[', ']', 1, 1}, 
	{'{', '}', 1, 1},
	{'"', '"', 0, 1}, 
	{'\'', '\'', 0, 1}
};

static const char* const keywords[] = {
	"False", 
	"None", 
	"True", 
	"and", 
	"as", 
	"assert", 
	"async", 
	"await",
	"break", 
	"class", 
	"continue", 
	"def", 
	"del", 
	"elif", 
	"else", 
	"except",
	"finally", 
	"for", 
	"from", 
	"global", 
	"if", 
	"import", 
	"in", 
	"is",
	"lambda", 
	"nonlocal", 
	"not", 
	"or", 
	"pass", 
	"raise", 
	"return", 
	"try",
	"while", 
	"with", 
	"yield"
};

static const char* const builtins[] = {
	"abs",
	"all",
	"any",
	"ascii",
	"bin",
	"bool",
	"breakpoint",
	"bytearray",
	"bytes",
	"callable",
	"chr",
	"classmethod",
	"compile",
	"complex",
	"delattr",
	"dict",
	"dir",
	"divmod",
	"enumerate",
	"eval",
	"exec",
	"filter",
	"float",
	"format",
	"frozenset",
	"getattr",
	"globals",
	"hasattr",
	"hash",
	"help",
	"hex",
	"id",
	"input",
	"int",
	"isinstance",
	"issubclass",
	"iter",
	"len",
	"list",
	"locals",
	"map",
	"max",
	"memoryview",
	"min",
	"next",
	"object",
	"oct",
	"open",
	"ord",
	"pow",
	"print",
	"property",
	"range",
	"repr",
	"reversed",
	"round",
	"set",
	"setattr",
	"slice",
	"sorted",
	"staticmethod",
	"str",
	"sum",
	"super",
	"tuple",
	"type",
	"vars",
	"zip",
	"__import__"
};

static int ident_start(uint32_t c) {
	return c == U'_' || 
		(c < 128 && isalpha((unsigned char) c)) || c >= 128;
}

static int ident_continue(uint32_t c) {
	return ident_start(c) 
		|| (c < 128 && isdigit((unsigned char) c));
}

static int word_char(uint32_t c) { 
	return ident_continue(c); 
}

static int space(uint32_t c) { 
	return c < 128 && isspace((unsigned char)c); 
}

static int equals
(
	const uint32_t* s,
	size_t a,
	size_t b,
	const char* w
) 
{
	size_t i = 0;
	
	while (w[i] && 
		a + i < b && 
		s[a + i] == (unsigned char)w[i])
	{
		i++;
	}
	
	return !w[i] && a + i == b;
}

static int in_words
(
	const uint32_t* s,
	size_t a,
	size_t b,
	const char* const* words,
	size_t n
)
{
	for (size_t i = 0; i < n; i++) {
		if (equals(s, a, b, words[i])) {
			return 1;
		}
	}
	
	return 0;
}

static int emit(
	struct token* t,
	size_t* n,
	size_t cap,
	enum highlight h,
	size_t a,
	size_t b
) 
{
	if (a == b) { return 1; }
	if (*n == cap) { return 0; };
	
	t[(*n)++] = (struct token) { h, a, b };
	
	return 1;
}

static size_t escape_length(const uint32_t* s, size_t len, size_t i) {
	if (i + 1 >= len || s[i] != U'\\') {
		return 0;
	}

	size_t end = i + 2;
	
	switch (s[i + 1]) {
	case U'x':
		while (end < len && end < i + 4 &&
			isxdigit((unsigned char)s[end]))
		{
			end++;
		}
		
		break;

	case U'u':
		while (end < len && end < i + 6 &&
			isxdigit((unsigned char)s[end]))
		{
			end++;
		}
		
		break;

	case U'U':
		while (end < len && end < i + 10 &&
			isxdigit((unsigned char)s[end]))
		{
			end++;
		}
		
		break;

	case U'N':
		if (end < len && s[end] == U'{') {
			while (end < len && s[end] != U'}') {
				end++;
			}
			
			if (end < len) {
				end++;
			}
		}
		
		break;
	
	default:
		if (s[i + 1] >= U'0' && s[i + 1] <= U'7') {
			while (end < len && end < i + 4 &&
				s[end] >= U'0' && s[end] <= U'7')
			{
				end++;
			}
		}
		
		break;
	}
	
	return end - i;
}

static void emit_string_body(
	const uint32_t* s,
	size_t begin,
	size_t end,
	struct token* tokens,
	size_t* count,
	size_t capacity,
	int raw
)
{
	size_t i = begin;
	size_t text = begin;
	
	while (i < end) {
		size_t n = raw ? 0 : escape_length(s, end, i);
		
		if (n == 0) {
			i++;
			continue;
		}
		
		emit(tokens, count, capacity, HL_STRING, text, i);
		emit(tokens, count, capacity, HL_NUMBER, i, i + n);
		
		i += n;
		text = i;
	}
	
	emit(tokens, count, capacity, HL_STRING, text, end);
}

static size_t scan_number
(
	const uint32_t* s,
	size_t n,
	size_t i
)
{
	size_t p = i;
	
	if (p + 1 < n && 
		s[p] == U'0' &&
		(s[p+1] == U'x' || 
			s[p+1] == U'X' || 
			s[p+1] == U'o' || 
			s[p+1] == U'O' || 
			s[p+1] == U'b' || 
			s[p+1] == U'B')) 
	{
		p += 2;
		
		while (p < n && 
			  (isalnum((unsigned char)s[p]) || 
			   	s[p] == U'_'))
		{
			p++;
		}
		
		return p;
	}
	
	while (p < n && 
		  ((s[p] >= U'0' && s[p] <= U'9') || s[p] == U'_')) 
	{
		p++;
	}
	
	if (p < n && 
		s[p] == U'.' && 
		p+1 < n && 
		s[p+1] >= U'0' && 
		s[p+1] <= U'9') 
	{
		p++;
		
		while (p < n && 
		((s[p] >= U'0' && s[p] <= U'9') || s[p] == U'_'))
		{
			p++;
		}
	}
	
	if (p < n && (s[p] == U'e' || s[p] == U'E')) {
		size_t q = p+1;
		
		if (q < n && (s[q] == U'+' || s[q] == U'-')) {
			q++;
		}
		
		size_t d = q;
		
		while (q < n && 
		((s[q] >= U'0' && s[q] <= U'9') || s[q] == U'_'))
		{
			q++;
		}
		
		if (q > d) {
			p = q;
		}
	}
	
	if (p < n && (s[p] == U'j' || s[p] == U'J')) {
		p++;
	}

	return p;
}

static size_t tokenize
(
	struct lexer* base,
	const uint32_t* s,
	size_t len,
	struct token* t,
	size_t cap,
	enum lex_state in,
	enum lex_state* out
)
{
	struct python_lexer* lx = (struct python_lexer*) base;
	
	size_t n = 0, i = 0;
	
	if (out) {
		*out = LEX_STATE_NORMAL;
	}
	
	if (!s || !t || !cap) {
		return 0;
	}
	
	if (lx->triple || 
		in == LEX_STATE_STRING || 
		in == LEX_STATE_CHAR) 
	{
		uint32_t q = lx->triple 
			? lx->quote 
			: (in == LEX_STATE_CHAR ? U'\'' : U'"');
		
		int triple = lx->triple;
		
		size_t p = 0, close = len;
		
		while (p < len) {
			if (s[p] == U'\\') {
				p += p+1 < len 
					? 2 
					: 1;
					
				continue; 
			}
			
			if (s[p] == q && 
			   (!triple || 
			       (p+2 < len && s[p+1] == q && s[p+2] == q))) 
			{ 
				close = p; 
				break; 
			}
			
			p++;
		}
		
		emit_string_body(s, 0, close, t, &n, cap, lx->raw);
		
		if (close == len) { 
			if (out) {
				*out = triple 
					? (q == U'"' 
						? LEX_STATE_STRING 
						: LEX_STATE_CHAR) 
					: in;
				
				return n;
			}
		}
		
		size_t width = triple ? 3 : 1;
		
		emit(t, &n, cap, HL_PUNCTUATION, close, close+width);
		
		lx->triple = 0; lx->quote = 0; lx->raw = 0; i = close + width;
	}
	
	while (i < len && n < cap) {
		if (space(s[i])) { 
			i++; 
			continue; 
		}
		
		if (s[i] == U'#') { 
			emit(t, &n, cap, HL_COMMENT, i, len); 
			break; 
		}
		
		size_t prefix = i, qpos = i;
		
		if (s[i] == U'r' || 
			s[i] == U'R' || 
			s[i] == U'b' || 
			s[i] == U'B' || 
			s[i] == U'f' || 
			s[i] == U'F' || 
			s[i] == U'u' || 
			s[i] == U'U') 
		{
			qpos++;
			
			if (qpos < len && 
			   (s[qpos] == U'r' || 
			        s[qpos] == U'R' || 
					s[qpos] == U'f' || 
					s[qpos] == U'F' || 
					s[qpos] == U'b' || 
					s[qpos] == U'B'))
			{
				qpos++;
			}
		}
		
		if (qpos < len && (s[qpos] == U'"' || s[qpos] == U'\'')) {
			uint32_t q = s[qpos];
			int raw = 0;
			for (size_t p = prefix; p < qpos; p++) {
				if (s[p] == U'r' || s[p] == U'R') raw = 1;
			}
			
			int triple = qpos+2 < len && 
				s[qpos+1] == q && s[qpos+2] == q;
			
			size_t width = triple 
				? 3 
				: 1, 
			body = qpos + width, p = body, close = len;
			
			emit(t, &n, cap, HL_SPECIFIER, prefix, qpos);
			emit(t, &n, cap, HL_PUNCTUATION, qpos, body);
			
			while (p < len) {
				if (s[p] == U'\\') { p += p+1 < len ? 2 : 1; continue; }
				if (s[p] == q && (!triple || (p+2 < len && s[p+1] == q && s[p+2] == q))) { close = p; break; }
				p++;
			}
			
			emit_string_body(s, body, close, t, &n, cap, raw);
			
			if (close < len) { 
				emit(
					t, 
					&n, 
					cap, 
					HL_PUNCTUATION, 
					close, 
					close + width
				); 
				
				i = close+width; 
			}
			
			else { 
				i = len;
				
				if (triple) { 
					lx->triple=1; 
					lx->quote=q; 
					lx->raw=raw;
					
					if (out) {
						*out=q==U'"'
							? LEX_STATE_STRING
							: LEX_STATE_CHAR; 
					} 
				}
			}
			
			continue;
		}
		
		if (s[i] >= U'0' && s[i] <= U'9') { 
			size_t b=i; 
			i = scan_number(s, len, i); 
			
			emit(t, &n, cap, HL_NUMBER, b, i); 
			continue; 
		}
		
		if (ident_start(s[i])) {
			size_t b=i++;
			
			while (i < len && ident_continue(s[i])) {
				i++;
			}
			
			enum highlight h=HL_NORMAL;
			
			if (in_words(s, b, i, keywords, ARRAY_SIZE(keywords))) {
				h = HL_KEYWORD;
			}
			
			else if (in_words(s, b, i, builtins, ARRAY_SIZE(builtins))) {
				h = HL_LIB_FUNCTION;
			}
			
			else if (s[b] >= U'A' && s[b] <= U'Z') {
				h = HL_TYPE;
			}
			
			else { 
				size_t p = i; 
				
				while(p < len && space(s[p])) {
					p++;
				}
				
				if(p < len && s[p] == U'(') {
					h=HL_FUNCTION;
				}
			}
			
			emit(t, &n, cap, h, b, i);
			
			continue;
		}
		
		static const char* const ops[] = {
			"**=",
			"//=",
			">>=",
			"<<=",
			":=",
			"**",
			"//",
			">>",
			"<<",
			">=",
			"<=",
			"==",
			"!=",
			"+=",
			"-=",
			"*=",
			"/=",
			"%=",
			"@=",
			"->",
			"&=",
			"|=",
			"^=",
			"+",
			"-",
			"*",
			"/",
			"%",
			"@",
			"=",
			">",
			"<",
			"&",
			"|",
			"^",
			"~"
		};
		
		int matched=0;
		
		for (size_t k = 0; k < ARRAY_SIZE(ops); k++) { 
			size_t m = 0; 
			
			while(ops[k][m]) {
				m++; 
			}
			
			if(i + m > len) {
				continue; 
			}
			
			size_t j=0; 
			
			while(j < m && s[i + j] == (unsigned char) ops[k][j]) {
				j++; 
			}
			
			if(j == m){
				emit(t, &n, cap, HL_OPERATOR, i, i + m);
				
				i += m;
				matched=1;
				break;
			} 
		}
		
		if(matched) {
			continue;
		}
		
		if (s[i ]== U'(' ||
			s[i]==U')' ||
			s[i]==U'[' ||
			s[i]==U']' ||
			s[i]==U'{' ||
			s[i]==U'}' ||
			s[i]==U',' ||
			s[i]==U'.' ||
			s[i]==U':' ||
			s[i] == U';')
		{
			emit(t, &n, cap, HL_PUNCTUATION, i, i + 1);
		}
		
		else {
			emit(t, &n, cap, HL_NORMAL, i, i + 1);
		}
		
		i++;
	}
	
	return n;
}

static void reset(struct lexer* b) {
	struct python_lexer* l = (struct python_lexer*) b;
	
	l->triple=0; 
	l->quote=0;
	l->raw=0;
}

static void destroy(struct lexer* b) { free(b); }

static struct lexer* create(void) {
	struct python_lexer* l= calloc(1, sizeof(*l));
	
	if(!l) {
		return NULL;
	}
	
	l->base.tokenize_line = tokenize; 
	l->base.destroy = destroy; 
	l->base.reset = reset;
	
	return &l->base;
}

static const struct language_rules rules={
	.pairs = pairs,
	.pair_count = ARRAY_SIZE(pairs),
	.comment_fmt = comment_fmt,
	.auto_indent = 1,
	.is_word_char = word_char
};

static const struct language_plugin plugin={
	.name = "python",
	.extensions = extensions,
	.extension_count = ARRAY_SIZE(extensions),
	.reserved_filenames = NULL,
	.reserved_filename_count = 0,
	.create_lexer = create,
	.rules = &rules
};

const struct language_plugin* plugin_init(void) { 
	return &plugin; 
}
