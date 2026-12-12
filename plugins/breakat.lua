--[[
	Purpose: break/split a string whenever encounters a pattern


	Args: pattern (optional, default = " ")
	Pattern that will be used to split the lines
]]--

local script = "breakat"

function show_error(message)
	nyt.set_prompt(script .. ": " .. message)
end

local default = " "
local pattern = arg[1] or default

local cx, cy = nyt.cursor()

local has_selection = nyt.has_selection()
local sx, sy
local ex, ey

function restore()
	nyt.set_cursor(cx, cy)
	
	if has_selection then
		nyt.select_range(sx, sy, ex, ey)
	else
		nyt.selection_clear()
	end
end

if not nyt.has_selection() then
	nyt.select_line(false)
else
	sx, 
	sy, 
	ex, 
	ey = nyt.get_selection_limits()
	
	nyt.complete_selection(false)
end

local content = nyt.get_selection()

if not content:find(pattern, 1, true) then
	show_error("no <pattern> has been found")
	
	restore()
	
	return
end

local indent = content:match("^[ \t]*")

if nyt.delete() ~= 0 then
	show_error("delete operation failed")
	return
end

content = content:gsub(pattern, "%0\n")
content = content:gsub("\n%s+", "\n" .. indent)

if nyt.insert(content) ~= 0 then
	if not nyt.undo() then
		show_error("insert and undo operations failed")
	else
		restore()
		show_error("insert operation failed, undo was called")
	end
end