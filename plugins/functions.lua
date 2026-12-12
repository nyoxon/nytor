--[[
	Purpose: creates a window containing all the functions defined
in the current file and the line number where they appear. The
content will be sorted in ascending order using the line number

	String format: a line of the window will have the following
format:

	line_number:function_name

	Args: you can pass the language that the ctags will consider.
If no language is specified, the current script uses a default language
]]--

local command = "ctags"
local handle = io.popen("command -v " .. command)
local exists = handle and handle:read("*a") ~= ""

if handle then
	handle:close()
end

if not exists then
	nyt.set_prompt(command .. " does not exist")
	
	return
end

local language = "C"

if arg[1] then
	language = string.lower(tostring(arg[1]))
	
	if not language then
		nyt.set_prompt("invalid language name")
		
		return
	end
end

local filename = nyt.actual_absolute()
local functions = {}

local handle = io.popen("ctags -x --language-force=" .. language .. " --kinds-C=f " .. filename)

-- a line of the ctags output is:
-- function_name function line_number file function_signature

if handle then
    for line in handle:lines() do
		-- We want the function name and the line number, that is:
		-- output[0] and output[2] or
		-- non-whitespace + whitespace + function + whitespace + number
        local name, line_number = line:match("^(%S+)%s+function%s+(%d+)")

        if name and line_number then
            table.insert(functions, line_number .. ":" .. name)
        end
    end

    handle:close()
else
	return
end

if #functions == 0 then
	nyt.set_prompt("no function has been found")
	
	return
end

table.sort(functions, function(a, b)
	local line_a = tonumber(a:match("^(%d+):"))
	local line_b = tonumber(b:match("^(%d+):"))
	
	return line_a < line_b
end)

local ok = nyt.window("center", functions, function(index, line)
	local number_line = tonumber(line:match("^(%d+):"))
	
	if number_line then
		nyt.set_cursor(1, number_line)
	end

	return 1
end)

if ok < 0 then
	nyt.set_prompt("failed")
end