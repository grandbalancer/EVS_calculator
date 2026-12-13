// Choice lists for the input forms: the rows of the books' tables (soil, rock, wood species,
// masonry material, charge placement, …) and the catalog items (detonators, wires, sources),
// each with the key the solvers expect, the label as printed, a hint with the printed value and
// the data status (the UI marks everything not verified by the user).
#pragma once

#include "pd/catalog.h"

#include <string>
#include <vector>

namespace pd {

struct Choice {
    std::string key;    // row key or record id
    std::string label;  // as in the book
    std::string hint;   // printed value of the main column, e.g. "0,97—1,19 кг/м³"
    Status status = Status::Checked;
};

// Rows of a table record ('rows' with 'key' and 'label'); 'column' gives the hint (may be empty).
// Throws CatalogError when the record does not exist.
std::vector<Choice> tableChoices(const Table<Record>& table, const std::string& id, const std::string& column);

// Columns of a table record (e.g. the rock categories of Table 29): key = column key.
std::vector<Choice> columnChoices(const Table<Record>& table, const std::string& id);

// Tab 2.
std::vector<Choice> woodSpecies(const Catalog& c);       // Table 17, hint: K for dry wood
std::vector<Choice> masonryMaterials(const Catalog& c);  // Table 19, hint: A
std::vector<Choice> chargePlacements(const Catalog& c);  // Table 20, hint: B without tamping
// Tab 3.
std::vector<Choice> soils(const Catalog& c);             // Table 23, hint: K
std::vector<Choice> visibleDepthRows(const Catalog& c);  // art. 162, hint: a
std::vector<Choice> camoufletRows(const Catalog& c);     // Table 26, hint: m for concentrated charges
std::vector<Choice> rockCategories(const Catalog& c);    // Table 29 columns
// ЭВС tab.
std::vector<Choice> detonatorChoices(const Catalog& c);
std::vector<Choice> wireChoices(const Catalog& c);
std::vector<Choice> sourceChoices(const Catalog& c);

}  // namespace pd
