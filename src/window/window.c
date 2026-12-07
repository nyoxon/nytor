#include <assert.h>

#include "window/window.h"
#include "window/action.h"

#define WINDOW_MAX_WIDTH_MULTIPLIER 0.5
#define WINDOW_MAX_HEIGHT_MULTIPLIER 0.5

size_t window_width(const Window* w)
{
	if (w->tsize.cols <= 2) {
		return 0;
	}
	size_t width = w->tsize.cols * w->sw;
	if (width == 0 && w->sw > 0) {
		width = 1;
	}
	return (width > w->tsize.cols - 2) ? w->tsize.cols - 2 : width;
}

size_t window_height(const Window* w)
{
	if (w->tsize.rows <= 2) {
		return 0;
	}
	size_t height = w->tsize.rows * w->sh;
	if (height == 0 && w->sh > 0) {
		height = 1;
	}
	return (height > w->tsize.rows - 2) ? w->tsize.rows - 2 : height;
}

static void set_valid_size(Window* w)
{
	if (w->sw > WINDOW_MAX_WIDTH_MULTIPLIER) {
		w->sw = WINDOW_MAX_WIDTH_MULTIPLIER;
	}

	if (w->sh > WINDOW_MAX_HEIGHT_MULTIPLIER) {
		w->sh = WINDOW_MAX_HEIGHT_MULTIPLIER;
	}
}

static void set_valid_pos(Window* w)
{
	size_t width = window_width(w);
	size_t height = window_height(w);

	if (width + 2 > w->tsize.cols) {
		w->pos.x = 0;
	}
	else if (w->pos.x + width + 2 > w->tsize.cols) {
		w->pos.x = w->tsize.cols - width - 2;
	}

	if (height + 2 > w->tsize.rows) {
		w->pos.y = 0;
	}
	else if (w->pos.y + height + 2 > w->tsize.rows) {
		w->pos.y = w->tsize.rows - height - 2;
	}
}

Window window_new(WindowOptions* options)
{
	Window w = {
		.pos_type = options->pos_type,
		.sw = options->sw,
		.sh = options->sh,
		.tab_size = options->tab_size,
		.tsize = options->tsize,
		.on_select = options->on_select};

	set_valid_size(&w);

	switch (options->pos_type) {
	case WINDOWPOS_CENTRALIZED:
		w.pos = (Position){
			(w.tsize.cols > window_width(&w) + 2)
				? (w.tsize.cols - window_width(&w) - 2) / 2
				: 0,
			(w.tsize.rows > window_height(&w) + 2)
				? (w.tsize.rows - window_height(&w) - 2) / 2
				: 0};

		break;

	case WINDOWPOS_CUSTOM:
		w.pos = options->pos;
		break;

	default:
		assert(1 == 2);
	}

	set_valid_pos(&w);

	vector_init(&w.content, sizeof(u32string), u32string_destructor);

	w.cursor.pos = POS_ZERO;
	w.cursor.preferred_column = 0;

	w.view.row_offset = 0;
	w.view.col_offset = 0;

	return w;
}

void window_close(Window* w)
{
	vector_free(&w->content);

	w->on_select = NULL;
}

size_t window_cursor_screen_x(const Window* w)
{
	if (w->content.size == 0) {
		return 0;
	}
	if (w->cursor.pos.y >= w->content.size) {
		return 0;
	}

	const u32string* line =
		vector_get_const(&w->content, w->cursor.pos.y);

	return file_to_screen_x(line, w->cursor.pos.x, w->tab_size);
}

void window_sync_cursor(Window* w)
{
	w->cursor.preferred_column = window_cursor_screen_x(w);
}

void window_update_size(Window* w, TerminalSize* tsize)
{
	w->tsize = *tsize;
	set_valid_size(w);
	if (w->pos_type == WINDOWPOS_CENTRALIZED) {
		w->pos =
			(Position){(tsize->cols > window_width(w) + 2)
						   ? (tsize->cols - window_width(w) - 2) / 2
						   : 0,
					   (tsize->rows > window_height(w) + 2)
						   ? (tsize->rows - window_height(w) - 2) / 2
						   : 0};
	}
	set_valid_pos(w);

	if (w->content.size == 0) {
		w->cursor.pos = POS_ZERO;
		w->view = (View){0};
		return;
	}
	if (w->cursor.pos.y >= w->content.size) {
		w->cursor.pos.y = w->content.size - 1;
	}
	const u32string* line =
		vector_get_const(&w->content, w->cursor.pos.y);
	cursor_clamp(&w->cursor, u32string_size(line), w->content.size);
	cursor_snap_to_grapheme(&w->cursor, line);
	window_cursor_update(w);
}
