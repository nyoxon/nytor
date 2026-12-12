--[[
	Purpose: prepend a pattern on the actual line or on the lines
captured by a selection.

	Args: pattern (mandatory)
	
	Details: if an error occurs, the script will attempt to return
to the previous state.
	This prepend operation will happen as a single operation.
]]--


local script = "prepend"
local pattern = arg[1]

function show_error(message)
	nyt.set_prompt(script .. ": " .. message)
end

if not pattern then
	nyt.set_prompt("Usage: " .. script .. " <pattern>")
	return
end

local has_selection = nyt.has_selection()

-- used to restore the actual state if an error occurs
local cx, cy = nyt.cursor()
local sx, sy, ex, ey

if not has_selection then
	nyt.select_line(false)
else
	sx,
	sy,
	ex,
	ey = nyt.get_selection_limits()
	
	nyt.selection_complete(false)
end

function restore()
	nyt.set_cursor(cx, cy)
	
	if not has_selection then
		nyt.selection_clear()
	else
		nyt.select_range(sx, sy, ex, ey)
	end
end

local content = nyt.get_selection()
local result = {}

for line in (content .. "\n"):gmatch("(.-)\n") do
	result[#result + 1] = pattern .. line
end

result = table.concat(result, "\n")

if nyt.delete() ~= 0 then
	show_error("delete operation failed")
	
	restore()
	
	return
end

if nyt.insert(result) ~= 0 then
	if not nyt.undo() then
		-- it's not possible to restore the previous state
		show_error("insert and undo operations failed")
	else
		restore()
		show_error("insert operation failed, undo called")
	end
	
	return;
end