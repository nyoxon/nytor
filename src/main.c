#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <signal.h>
#include <getopt.h>
#include <dlfcn.h>
#include <poll.h>
#include <locale.h>
#include <errno.h>

#include "editor/core/action.h"
#include "editor/input/input.h"
#include "editor/render/render.h"
#include "editor/editor.h"
#include "plugins/plugin.h"
#include "terminal/parser.h"

#define TARGET_FPS 40 // it's already enough

static int iterations = 0;

static volatile sig_atomic_t exit_requested = 0;
static volatile sig_atomic_t terminal_resized = 0;

static void handle_exit_signal(int sig);
static void handle_sigwinch(int sig);
static void crash_handler(int sig);

static void install_handlers(void);

static void print_help(void);

static uint32_t frame_interval_ms(uint32_t fps);

static int
parse_args(int argc, char* argv[], EditorOptions* eoptions);

int main(int argc, char* argv[])
{
	setlocale(LC_ALL, ""); // optional


	// --- PARSE CLI ARGUMENTS ---
	EditorOptions eoptions = {.debug_mode = 0, .start_readonly = 0};

	int ret = parse_args(argc, argv, &eoptions);

	if (ret == 1) { // program does not need to run
		return 0;
	}

	char** filenames = NULL;

	// ensures that the filepath will differ from the defined
	// cli arguments used by getopt_long
	if (optind != argc) {
		filenames = argv + optind;
	}

	eoptions.filenames = filenames;
	eoptions.filename_count = argc - optind;


	// --- EDITOR INIT AND CONFIGURATIONS ---
	Editor editor = {0};

	Result result;
	result_init(&result);

	if (editor_init(&editor, &eoptions, &result) < 0) {
		if (result.type != ERROR_OK) {
			fprintf(stderr, "%s", result_reason(&result));
		}

		fprintf(stderr, "\n");

		result_free(&result);

		return 1;
	}

	result_free(&result);


	// --- TERMINAL INIT ---
	activate_terminal();
	install_handlers();
	detect_clipboard_backend();


	/// --- POLL INIT ---
	struct pollfd fds[] = {
		{.fd = STDIN_FILENO, .events = POLLIN},
		{.fd = editor.file_watch_fd, .events = POLLIN}};


	// i don't think using timeout in the poll
	// when in debug mode is very useful, but whatever
	int timeout =
		(editor.debug_mode) ? (int)frame_interval_ms(TARGET_FPS) : -1;


	/// --- MAIN LOOOOOOOP ---
	int running = 1;
	RenderNeed need_render = RENDER_EDITOR;

	while (running) {
		/*
		Flow:

		signals -> 
			file watch ->
				render -> 
					log -> poll (user input/file watch, may block)
		*/


		/// --- SIGNALS ---
		if (exit_requested) {
			deactivate_terminal();
			editor_free(&editor);

			return 0;
		}

		if (terminal_resized &&
			update_terminal_size(&editor.tsize) == 0)
		{
			editor_update_size(&editor);

			terminal_resized = 0;
			need_render = RENDER_EDITOR;
		}

		if (editor.suspend) {
			editor_suspend(&editor);

			need_render = RENDER_EDITOR; // maybe unnecessary
		}


		/// --- FILE WATCH ---
		if (editor_get_actual_file(&editor)->file.filename &&
			editor_file_changed(editor_get_actual_file(&editor)))
		{
			editor_handle_file_change(&editor);
			need_render = RENDER_EDITOR;
		}


		/// --- RENDER ---
		if (need_render == RENDER_EDITOR) {
			editor_update_syntax(&editor);
			editor_render(&editor);
			need_render = RENDER_NONE;
		}
		else if (need_render == RENDER_PROMPT) {
			if (editor.status_bar.active) {
				prompt_draw(
					&editor.status_bar,
					&editor.config.ui.status_bar,
					&editor.tsize);
			}
			else {
				editor_update_syntax(&editor);
				editor_render(&editor);
			}
			need_render = RENDER_NONE;
		}


		/// --- POLL / PENDING INPUT ---
		if (parser_has_pending_input()) {
			if (editor.debug_mode) {
				log_write(
					&editor.log, "\nITERATION %zu\n", iterations);
				iterations += 1;
			}

			struct event event = parser_read_key();
			RenderNeed input_need = RENDER_EDITOR;
			running =
				editor_handle_input(&editor, event, &input_need);
			if (input_need > need_render) {
				need_render = input_need;
			}
			continue;
		}

		int ret = poll(fds, 2, timeout);

		// MAYBE: there is a possibility that a typical
		// race condition could occur in this program:
		//
		// - the while loop's check passes (running = 1)
		// - exit_requested = 0
		// - the program goes through the check for
		// exit_requested (and passes)
		// - a stop signal arrives (exit_requested = 1)
		// - the program blocks in poll
		// - the program will only handle the
		// signal once a event from the poll's fd
		// occurs (input from user or watch file)
		// or its timeout expires
		//
		// since the program uses poll with a non-negative
		// timeout, there will simply be a delay
		// before the signal is handled
		// there are several solutions to this problem,
		// such as using pselect/ppoll, a self-pipe + signalfd etc
		// but i don't see it as a something very
		// important to care about and because
		// i'm feeling really lazy at the moment
		// i'm writing this comment

		if (ret > 0) {
			if (editor.debug_mode) {
				log_write(
					&editor.log, "\nITERATION %zu\n", iterations);
				iterations += 1;
			}

			if (fds[0].revents & POLLIN) {
				struct event event = parser_read_key();

				RenderNeed input_need = RENDER_EDITOR;
				running =
					editor_handle_input(&editor, event, &input_need);
				if (input_need > need_render) {
					need_render = input_need;
				}
			}

			if (fds[1].revents & POLLIN) {
				editor_check_file_watch(&editor);
			}
		}

		else if (ret == -1) {
			if (errno == EINTR) {
				continue;
			}

			break; // MAYBE: maybe a better handler
		}
	}

	/// --- "goodbye, world!\n" ---
	deactivate_terminal();
	editor_free(&editor);

	return 0;
}

// --- AUX FUNCTIONS ---

static void handle_exit_signal(int sig)
{
	(void)sig;
	exit_requested = 1;
}

static void handle_sigwinch(int sig)
{
	(void)sig;
	terminal_resized = 1;
}

// this function isn't async-whatever-safe,
// but it's better than leaving the user's terminal
// behaving strangely
static void crash_handler(int sig)
{
	deactivate_terminal();

	signal(sig, SIG_DFL);
	raise(sig);
}

void install_handlers(void)
{
	struct sigaction sa = {0};

	sa.sa_handler = handle_exit_signal;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;

	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGHUP, &sa, NULL);

	sa.sa_handler = handle_sigwinch;

	sigaction(SIGWINCH, &sa, NULL);

	sa.sa_handler = crash_handler;

	sigaction(SIGABRT, &sa, NULL);
	sigaction(SIGSEGV, &sa, NULL);
	sigaction(SIGILL, &sa, NULL);
	sigaction(SIGBUS, &sa, NULL);
	sigaction(SIGFPE, &sa, NULL);

	signal(SIGINT, SIG_IGN);
}

static uint32_t frame_interval_ms(uint32_t fps)
{
	return (1000 + fps / 2) / fps;
}

static void print_help(void)
{
	printf(
		"nytor - terminal text editor\n"
		"\n"
		"USAGE\n"
		"    nyt [OPTIONS] [FILE...]\n"
		"\n"
		"OPTIONS\n"
		"    -h, --help       Print this help message\n"
		"    -d, --debug      Enable debug mode\n"
		"    -r, --readonly   Open files in read-only mode\n"
		"    -v, --version    Print version information\n"
		"    -c, --config     Open the first available config file\n"
		"\n"
		"NOTES\n"
		"    Options must precede file paths. Arguments appearing\n"
		"    after a file path are treated as file paths.\n"
		"\n"
		"DOCUMENTATION\n"
		"    man nyt\n"
		"    https://github.com/nyoxon/nytor\n");
}

static int parse_args(int argc, char* argv[], EditorOptions* eoptions)
{
	int opt;

	struct option long_opts[] = {
		{"debug", no_argument, 0, 'd'},
		{"config", no_argument, 0, 'c'},
		{"help", no_argument, 0, 'h'},
		{"version", no_argument, 0, 'v'},
		{"readonly", no_argument, 0, 'r'},

		{0, 0, 0, 0}};

	while ((opt = getopt_long(
				argc, argv, "+dcvhr", long_opts, NULL)) > 0)
	{
		switch (opt) {
		case 'd':
			eoptions->debug_mode = 1;
			break;

		case 'c':
			eoptions->open_config = 1;
			break;

		case 'h':
			print_help();
			return 1;

		case 'v':
			printf("nytor %s\n", NYTOR_VERSION);
			return 1;

		case 'r':
			eoptions->start_readonly = 1;
			break;

		default:
			break;
		}
	}

	return 0;
}
