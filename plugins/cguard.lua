local filename = nyt.actual_filename()

if not filename or #filename == 0 then
	return
end

local line_count = nyt.actual_line_count()

if line_count == 0 then
	return
end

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