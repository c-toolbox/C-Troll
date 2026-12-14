-- Applications can also be described by Lua scripts. A script returns either a single
-- table, which describes one application, or a list of such tables. The tables use the
-- same keys as the JSON files, and C-Troll treats the applications from scripts exactly
-- the same as the ones from JSON files.
--
-- This example creates one application for each version of the same program, which would
-- otherwise require a separate JSON file for every version.

local versions = { "1.0", "1.1", "2.0" }

local applications = {}
for _, version in ipairs(versions) do
  local folder = "C:/Example/" .. version

  local application = {
    version = 1,
    name = "Example " .. version,
    executable = folder .. "/bin/example.exe",
    workingDirectory = folder,
    tags = { "generated" },
    configurations = {
      { name = "Default" },
      { name = "Windowed", parameters = "--windowed" }
    },
    clusters = {
      { name = "Local" },
      { name = "Local+Office" }
    }
  }

  table.insert(applications, application)
end

return applications
