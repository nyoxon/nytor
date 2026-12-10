local selection = nyt.has_selection()

local content = ""
local ignore_auto_indent = true

if selection then
	local _, ay, _, by = nyt.get_selection_limits()
	local by_size = nyt.line_size(by)

	nyt.selection_clear()
	nyt.select_range(1, ay, by_size + 1, by)

	content = nyt.get_selection()
	nyt.selection_clear()

	nyt.set_cursor(by_size + 1, by)
else
	local _, y = nyt.cursor()
	local line_size = nyt.line_size(y)

	_, content = nyt.line(y)
	nyt.set_cursor(line_size + 1, y)
end

nyt.insert_newline(ignore_auto_indent)
nyt.insert(content)
nyt.selection_clear()