local script = "cguard"

function show_error(message)
	nyt.set_prompt(script .. ": " .. message)
end

local filename = nyt.actual_filename()

if not filename or #filename == 0 then
	show_error("file must be titled")
	return
end

local line_count = nyt.actual_line_count()

local guard = filename:upper():gsub("[^%w]", "_")
local size = nyt.line_size(line_count)

nyt.set_cursor(size + 1, line_count)
nyt.insert_newline(true)
nyt.insert("#endif")

nyt.set_cursor(1, 1)
nyt.insert_newline(true)
nyt.set_cursor(1, 1)
nyt.insert("#ifndef " .. guard)
nyt.insert_newline(true)
nyt.insert("#define " .. guard)
nyt.selection_clear()
nyt.insert_newline(true)

nyt.set_all_lines_dirty(current)