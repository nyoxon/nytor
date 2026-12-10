#ifndef WINDOW_RENDER_H
#define WINDOW_RENDER_H

#include "window/window.h"
#include "terminal/style.h"
#include "terminal/output.h"

#define UP_LEFT U'┌'
#define UP_RIGHT U'┐'
#define DOWN_LEFT U'└'
#define DOWN_RIGHT U'┘'
#define HORIZONTAL U'─'
#define VERTICAL U'│'

void window_draw(
	TermOutput* out,
	const Window* window,
	const struct window_color* color);

void window_move_screen_cursor(TermOutput* out, const Window* w);
int window_cursor_is_visible(const Window* w);
void window_clamp_cursor_to_view(Window* w);

#endif
