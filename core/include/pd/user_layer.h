// User-defined elements (v1 extra): the user's own detonators, wires and current sources in a
// separate layer (files in %APPDATA% on Windows), with the same schema as the built-in data.
// Built-in data is never changed. User records are marked user = true; their status is
// "verified" because the user entered them, and their source is {"book": "user"}.
#pragma once

#include "pd/catalog.h"
#include "pd/json.h"

#include <string>
#include <vector>

namespace pd {

// Categories of the user layer and their file names.
enum class UserCategory { Detonators, Wires, Sources };
const char* userFileName(UserCategory c);  // "user_detonators.json", ...
const char* userCategoryKey(UserCategory c);  // "detonators", "wires", "sources"

// Kinds of current sources the ЭВС solver checks: capacitor_machine, magnetoelectric_machine,
// dry_battery, accumulator, power_station, mains.
std::vector<std::string> userSourceKinds();

// An empty record to fill in the form: id, name, kind, the parameters the solver needs (with
// units, value 0), the user source and status. For machines: one empty limits row.
json::Value userTemplate(UserCategory c, const std::string& sourceKind = "dry_battery");

// Checks one record against what the solver needs. Returns Russian messages, empty when fine.
// 'catalog' is the loaded built-in (and other user) data: the id must be new.
std::vector<std::string> checkUserRecord(const Catalog& catalog, UserCategory c, const json::Value& item);

// JSON text of a user file with the given records.
std::string userFileText(UserCategory c, const std::vector<json::Value>& items);

// Adds a user file to the catalog (user = true). Returns Russian errors instead of throwing;
// on errors nothing is added.
std::vector<std::string> addUserFile(Catalog& catalog, UserCategory c, const std::string& text);

}  // namespace pd
