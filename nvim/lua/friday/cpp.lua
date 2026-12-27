-- C/C++ header ⇄ source: find or create the partner file, and define what the header declares.
local M = {}

local header_exts = { h = true, hpp = true, hh = true, hxx = true }
local source_exts = { cpp = true, cc = true, cxx = true, c = true }
-- Where projects keep each kind, when the partner's folder is still empty.
local header_dirs = { "include", "inc", "headers", "header files" }
local source_dirs = { "src", "source", "sources", "source files" }
local skip_dirs = { build = true, node_modules = true, out = true }

local function split(path) -- dir, stem, ext
  local name = vim.fs.basename(path)
  local stem, ext = name:match("^(.+)%.([^.]+)$")
  return vim.fs.dirname(path), stem or name, ext and ext:lower()
end

local function project_root(path)
  local cwd = vim.fn.getcwd()
  return vim.fs.relpath(cwd, path) and cwd or vim.fs.dirname(vim.fs.dirname(path))
end

-- Same-named files with one of exts; the nearest to path first.
local function find_partners(path, exts)
  local dir, stem = split(path)
  local root, found = project_root(path), {}
  local walk = vim.fs.dir(root, {
    depth = 8,
    skip = function(d)
      local name = vim.fs.basename(d)
      return not (skip_dirs[name] or name:match("^%."))
    end,
  })
  for rel, kind in walk do
    local _, s, e = split(rel)
    if kind == "file" and s == stem and exts[e] then
      found[#found + 1] = vim.fs.joinpath(root, rel)
    end
  end
  local function shared(p) -- length of the folder path p shares with dir
    local a, b, n = vim.fs.dirname(p) .. "/", dir .. "/", 0
    while n < #a and a:sub(n + 1, n + 1) == b:sub(n + 1, n + 1) do
      n = n + 1
    end
    return n
  end
  table.sort(found, function(a, b)
    local sa, sb = shared(a), shared(b)
    return sa ~= sb and sa > sb or #a < #b
  end)
  return found
end

local function exts_in(dir, exts) -- extension -> count, and the total
  local counts, total = {}, 0
  for name, kind in vim.fs.dir(dir) do
    local _, _, e = split(name)
    if kind == "file" and exts[e] then
      counts[e], total = (counts[e] or 0) + 1, total + 1
    end
  end
  return counts, total
end

-- Path for a new partner of path: the folder that already holds that kind of file.
local function new_partner(path, exts, dirs, default_ext)
  local dir, stem = split(path)
  local best, counts = dir, nil
  local here, n = exts_in(dir, exts)
  if n > 0 then
    counts = here
  else
    local parent, most = vim.fs.dirname(dir), 0
    for name, kind in vim.fs.dir(parent) do
      if kind == "directory" then
        local c, total = exts_in(vim.fs.joinpath(parent, name), exts)
        local conventional = vim.tbl_contains(dirs, name:lower())
        if total > most or (most == 0 and conventional and best == dir) then
          best, counts, most = vim.fs.joinpath(parent, name), c, total
        end
      end
    end
  end
  local ext, most = default_ext, 0 -- the folder's usual extension
  for e, c in pairs(counts or {}) do
    if c > most then
      ext, most = e, c
    end
  end
  return vim.fs.joinpath(best, stem .. "." .. ext)
end

-- Text of a buffer if it's loaded (unsaved edits count), else of the file.
local function contents(path)
  local buf = vim.fn.bufnr(path)
  local lines = buf ~= -1 and vim.api.nvim_buf_is_loaded(buf) and vim.api.nvim_buf_get_lines(buf, 0, -1, false)
    or vim.fn.readfile(path)
  return table.concat(lines, "\n")
end

local function parse(src)
  return vim.treesitter.get_string_parser(src, "cpp"):parse()[1]:root()
end

local function text(node, src)
  return vim.treesitter.get_node_text(node, src)
end

local function squash(s)
  return (s:gsub("%s+", ""))
end

-- The function_declarator under any `*` or `&`.
local function function_declarator(node)
  while node do
    local t = node:type()
    if t == "function_declarator" then
      return node
    elseif t == "pointer_declarator" or t == "reference_declarator" then
      node = node:field("declarator")[1] or node:named_child(0)
    else
      return nil
    end
  end
end

-- The parameter's name node, inside `*`, `&` or `[]`.
local function param_name(node)
  local d = node:field("declarator")[1]
  while d and d:type() ~= "identifier" do
    d = d:field("declarator")[1] or d:named_child(0)
  end
  return d
end

local function byte_range(node)
  local _, _, s = node:start()
  local _, _, e = node:end_()
  return s, e
end

-- "int,conststd::string&": parameter types without names or defaults, to match overloads.
local function param_types(fn, src)
  local types = {}
  for p in fn:field("parameters")[1]:iter_children() do
    if p:named() and p:type() ~= "comment" then
      local s, e = byte_range(p)
      local cut = param_name(p)
      local default = p:field("default_value")[1]
      local t = src:sub(s + 1, e)
      if default then
        local _, de = byte_range(default)
        local ds = select(2, byte_range(p:field("declarator")[1] or p:field("type")[1]))
        t = src:sub(s + 1, ds) .. src:sub(de + 1, e)
      end
      if cut then
        local cs, ce = byte_range(cut)
        t = t:sub(1, cs - s) .. t:sub(ce - s + 1)
      end
      types[#types + 1] = squash(t)
    end
  end
  return table.concat(types, ",")
end

local function is_const(fn, src)
  for c in fn:iter_children() do
    if c:type() == "type_qualifier" and text(c, src) == "const" then
      return true
    end
  end
  return false
end

-- Keywords that only belong on the declaration inside the class.
local dropped = { "static", "virtual", "explicit", "inline", "extern", "friend", "mutable" }

local function has_word(node, src, words)
  for c in node:iter_children() do
    local t = c:type()
    if (t == "storage_class_specifier" or t == "type_qualifier") and vim.tbl_contains(words, text(c, src)) then
      return true
    end
  end
  return false
end

-- Qualifies names of types nested in the class: `Node*` -> `List::Node*`.
local function qualify(s, scope, nested)
  return (s:gsub("()([%a_][%w_]*)", function(at, word)
    if nested[word] and s:sub(at - 2, at - 1) ~= "::" then
      return scope .. word
    end
  end))
end

-- One declaration's out-of-class definition, or nil if it needs none.
local function definition(node, src, scope, nested, indent, ns)
  local decl = node:field("declarator")[1]
  if not decl or has_word(node, src, { "inline", "constexpr", "consteval" }) then
    return nil
  end
  local start, ds = byte_range(node), byte_range(decl)
  local prefix = src:sub(start + 1, ds):gsub("%[%[.-%]%]", "")
  for _, w in ipairs(dropped) do
    prefix = prefix:gsub("%f[%w_]" .. w .. "%f[^%w_]", "")
  end
  local class = scope:sub(ns + 1) -- written inside `namespace ... {`, so only the class part
  prefix = vim.trim(qualify(prefix:gsub("%s+", " "), class, nested))

  local fn = function_declarator(decl)
  if not fn then -- a static data member needs one definition
    if scope == "" or not has_word(node, src, { "static" }) or has_word(node, src, { "const" }) then
      return nil
    end
    local name = text(decl, src)
    return { key = squash(scope .. name), name = squash(scope .. name), params = "", ns = ns,
      text = ("%s %s%s{};"):format(prefix, class, name) }
  end
  if node:field("default_value")[1] then -- `= 0`: pure virtual
    return nil
  end

  -- Rewrite the declarator: qualified name, no default arguments, no override/final.
  local edits = {}
  local name = fn:field("declarator")[1]
  local s, e = byte_range(name)
  edits[#edits + 1] = { s, e, class .. text(name, src) }
  for p in fn:field("parameters")[1]:iter_children() do
    local default = p:field("default_value")[1]
    if default then
      local _, de = byte_range(default)
      local _, before = byte_range(p:field("declarator")[1] or p:field("type")[1])
      edits[#edits + 1] = { before, de, "" }
    end
  end
  local prev
  for c in fn:iter_children() do
    if c:type() == "virtual_specifier" then
      edits[#edits + 1] = { select(2, byte_range(prev)), select(2, byte_range(c)), "" }
    end
    prev = c
  end
  table.sort(edits, function(a, b)
    return a[1] > b[1]
  end)
  local ds2, de2 = byte_range(decl)
  local out = src:sub(ds2 + 1, de2)
  for _, ed in ipairs(edits) do
    out = out:sub(1, ed[1] - ds2) .. ed[3] .. out:sub(ed[2] - ds2 + 1)
  end
  local marks, rest = out:match("^([%*&%s]*)(.*)$") -- `* create(int)`: the `*` joins the type
  local signature = prefix .. squash(marks) .. (prefix ~= "" and " " or "") .. rest
  local qname = squash(scope .. text(name, src))
  local params = param_types(fn, src)
  return {
    key = qname .. "(" .. params .. ")" .. (is_const(fn, src) and "const" or ""),
    name = qname,
    params = params,
    ns = ns, -- length of the namespace part of the name
    text = signature .. " {\n" .. indent .. "// TODO: implement\n}",
  }
end

local class_types = { class_specifier = true, struct_specifier = true }

-- Every definition the header's declarations need, in header order.
local function declared(src, indent)
  local out = {}
  local walk

  local function class(spec, scope, ns)
    local name, body = spec:field("name")[1], spec:field("body")[1]
    if not (name and body) then
      return
    end
    local inner = scope .. squash(text(name, src)) .. "::"
    local nested = {}
    for c in body:iter_children() do
      local t = c:type()
      local spec2 = class_types[t] and c or (t == "field_declaration" and c:field("type")[1])
      if spec2 and (class_types[spec2:type()] or spec2:type() == "enum_specifier") then
        local n = spec2:field("name")[1]
        if n then
          nested[text(n, src)] = true
        end
      elseif t == "alias_declaration" or t == "type_definition" then
        local n = c:field("name")[1] or c:field("declarator")[1]
        if n then
          nested[text(n, src)] = true
        end
      end
    end
    walk(body, inner, nested, ns)
  end

  walk = function(node, scope, nested, ns)
    for c in node:iter_children() do
      local t = c:type()
      if t == "namespace_definition" then
        local name, body = c:field("name")[1], c:field("body")[1]
        if name and body then -- not anonymous ones: those stay in the header
          local inner = scope .. squash(text(name, src)) .. "::"
          walk(body, inner, {}, #inner)
        end
      elseif t == "linkage_specification" then -- extern "C" { ... }
        local body = c:field("body")[1]
        if body and body:type() == "declaration_list" then
          walk(body, scope, nested, ns)
        end
      elseif class_types[t] then
        class(c, scope, ns)
      elseif t == "field_declaration" or t == "declaration" then
        local type = c:field("type")[1]
        if type and class_types[type:type()] then
          class(type, scope, ns)
        end
        out[#out + 1] = definition(c, src, scope, nested, indent, ns)
      end
      -- Skipped: templates, friends and bodies already in the header.
    end
  end

  walk(parse(src), "", {}, 0)
  return out
end

-- Keys of what the source already defines, and qualified name+count -> how many.
local function defined(src)
  local keys, names = {}, {}
  local function walk(node, scope)
    for c in node:iter_children() do
      local t = c:type()
      if t == "namespace_definition" then
        local name, body = c:field("name")[1], c:field("body")[1]
        if body then
          walk(body, name and scope .. squash(text(name, src)) .. "::" or scope)
        end
      elseif t == "function_definition" then
        local fn = function_declarator(c:field("declarator")[1])
        if fn then
          local qname = scope .. squash(text(fn:field("declarator")[1], src))
          local params = param_types(fn, src)
          keys[qname .. "(" .. params .. ")" .. (is_const(fn, src) and "const" or "")] = true
          local count = qname .. "/" .. #vim.split(params, ",", { trimempty = true })
          names[count] = (names[count] or 0) + 1
        end
      elseif t == "declaration" then -- `int Cache::hits{};`
        local d = c:field("declarator")[1]
        d = d and (d:field("declarator")[1] or d)
        if d and d:type() == "qualified_identifier" then
          keys[scope .. squash(text(d, src))] = true
        end
      end
    end
  end
  walk(parse(src), "")
  return keys, names
end

-- Path from folder `from` to file `to`, with `..` where needed.
local function relative(from, to)
  local a, b = vim.split(from, "/", { trimempty = true }), vim.split(to, "/", { trimempty = true })
  local i = 1
  while i <= #a and i < #b and a[i] == b[i] do
    i = i + 1
  end
  local parts = {}
  for _ = i, #a do
    parts[#parts + 1] = ".."
  end
  return table.concat(vim.list_extend(parts, vim.list_slice(b, i)), "/")
end

-- Adds the header's missing definitions (and its #include) to the source buffer.
function M.implement(header, buf)
  local indent = string.rep(" ", vim.bo[buf].shiftwidth > 0 and vim.bo[buf].shiftwidth or 4)
  local src = table.concat(vim.api.nvim_buf_get_lines(buf, 0, -1, false), "\n")
  local keys, names = defined(src)
  local wanted = declared(contents(header), indent)

  -- Header overloads per name+count: a looser match is only safe without them.
  local overloads = {}
  for _, d in ipairs(wanted) do
    local count = d.name .. "/" .. #vim.split(d.params, ",", { trimempty = true })
    overloads[count] = (overloads[count] or 0) + 1
  end
  local missing = {}
  for _, d in ipairs(wanted) do
    local count = d.name .. "/" .. #vim.split(d.params, ",", { trimempty = true })
    local short = d.ns + 1 -- the name after `using namespace`
    local loose = overloads[count] == 1 -- the types may be spelled differently
      and ((names[count] or 0) > 0 or (names[count:sub(short)] or 0) > 0)
    if not (keys[d.key] or keys[d.key:sub(short)] or loose) then
      missing[#missing + 1] = d
    end
  end

  local include = relative(vim.fs.dirname(vim.api.nvim_buf_get_name(buf)), header)
  local _, stem, ext = split(header)
  local has_include = src:find('#include%s*["<][^">]-' .. vim.pesc(stem .. "." .. ext) .. '[">]') ~= nil
  if not has_include then -- after the last #include at the top, else first
    local lines, at = vim.api.nvim_buf_get_lines(buf, 0, -1, false), 0
    for i, l in ipairs(lines) do
      if l:match("^%s*#include") then
        at = i
      elseif not l:match("^%s*$") and not l:match("^%s*//") and not l:match("^%s*#") then
        break
      end
    end
    local add = { ('#include "%s"'):format(include) }
    if at == 0 and vim.trim(src) ~= "" then
      add[2] = ""
    end
    vim.api.nvim_buf_set_lines(buf, at, at, false, add)
  end

  if #missing > 0 then
    local lines, open_ns = {}, ""
    local function close()
      if open_ns ~= "" then
        vim.list_extend(lines, { "", "}  // namespace " .. open_ns })
      end
    end
    for _, d in ipairs(missing) do
      local ns = d.key:sub(1, d.ns):gsub("::$", "")
      if ns ~= open_ns then -- definitions go in their namespace: return types resolve there
        close()
        if ns ~= "" then
          vim.list_extend(lines, { "", "namespace " .. ns .. " {" })
        end
        open_ns = ns
      end
      lines[#lines + 1] = ""
      vim.list_extend(lines, vim.split(d.text, "\n"))
    end
    close()
    local last = vim.api.nvim_buf_get_lines(buf, -2, -1, false)[1]
    if last == "" then -- one blank line between definitions, not two
      table.remove(lines, 1)
    end
    vim.api.nvim_buf_set_lines(buf, -1, -1, false, lines)
  end
  return #missing, not has_include
end

local function open(path)
  vim.cmd.edit(vim.fn.fnameescape(path))
  return vim.api.nvim_get_current_buf()
end

-- Space c h: to the partner file, creating it if missing; arriving at the source defines what's missing.
function M.switch()
  local path = vim.api.nvim_buf_get_name(0)
  local _, _, ext = split(path)
  if path == "" or not (header_exts[ext] or source_exts[ext]) then
    vim.notify("Friday: not a C/C++ header or source file", vim.log.levels.WARN)
    return
  end
  if header_exts[ext] then
    local partner = find_partners(path, source_exts)[1]
    local created = partner == nil
    partner = partner or new_partner(path, source_exts, source_dirs, "cpp")
    local buf = open(partner)
    local count, included = M.implement(path, buf)
    if created then
      vim.cmd("silent write")
    end
    local what = {}
    if created then
      what[#what + 1] = "created " .. vim.fn.fnamemodify(partner, ":~:.")
    end
    if count > 0 then
      what[#what + 1] = ("added %d definition%s (u to undo)"):format(count, count == 1 and "" or "s")
    elseif included and not created then
      what[#what + 1] = "added the #include"
    end
    if #what > 0 then
      vim.notify("Friday: " .. table.concat(what, ", "))
    end
  else
    local partner = find_partners(path, header_exts)[1]
    if partner then
      open(partner)
    else
      partner = new_partner(path, header_exts, header_dirs, "h")
      open(partner)
      vim.api.nvim_buf_set_lines(0, 0, -1, false, { "#pragma once", "" })
      vim.cmd("silent write")
      vim.notify("Friday: created " .. vim.fn.fnamemodify(partner, ":~:."))
    end
  end
end

return M
