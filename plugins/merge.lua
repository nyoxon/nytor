--[[
	Purpose: merges the lines captured by a selection into
a single line.

	Args: separator (optional, default = "")
	String that will be added between the lines
]]--

local default = ""
local separator = arg[1] or default

if not nyt.has_selection() then
	nyt.set_prompt("operation denied: empty selection")
	
	return
end

local _, y1, _, y2 = nyt.get_selection_limits()

if y1 == y2 then
	nyt.set_prompt("operation ignored: single line selection")

	return
end

nyt.selection_complete(false)

local content = nyt.get_selection()

nyt.delete()

content = content:gsub("[\r\n]+", separator)

nyt.insert(content)