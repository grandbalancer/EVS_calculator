// Calculation report: input data, result, warnings, layout drawing, solution trace with sources
// and the list of data records not yet verified by the user. One model for all three tabs.
// toHtml() writes simple HTML that both a browser and Qt's QTextDocument render (print, PDF):
// tables with border attributes, no CSS layout. Drawings are inline SVG for a browser, or
// <img src="drawing:N"> placeholders that the Qt app resolves to pictures it paints itself.
#pragma once

#include "pd/catalog.h"
#include "pd/drawing.h"
#include "pd/evs.h"
#include "pd/evs_document.h"
#include "pd/soils.h"
#include "pd/structures.h"
#include "pd/trace.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace pd {

struct ReportItem {
    std::string label;
    std::string value;
};

struct Report {
    std::string title;
    std::vector<ReportItem> inputs;
    std::vector<ReportItem> results;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    std::vector<std::string> notes;     // conventions, e.g. "Расчёт в тротиле"
    std::vector<Drawing> drawings;
    std::vector<CalcStep> steps;
    std::map<std::string, Status> records;  // data records used, by id
};

enum class ReportImages {
    InlineSvg,   // a browser or an HTML file
    Placeholder  // <img src="drawing:N" width=W height=H>, for QTextDocument
};

std::string toHtml(const Catalog& catalog, const Report& report, ReportImages images = ReportImages::InlineSvg);

// Russian description of a record status for the report ("переписано, ждёт сверки").
const char* statusText(Status s);

// Name of a data record of any built-in category by id ("" when unknown).
std::string recordName(const Catalog& catalog, const std::string& id);

// ---- Builders: input description in the book units, result, trace ------------------------------
// 'scheme': drawEvs of the network (reverse mode or the editor), shown under the result.
Report reportEvs(const Catalog& catalog, const EvsInput& in, const EvsResult& r, const Drawing* scheme = nullptr);
// Network drawn in the editor (or opened from a .evs file). A standard scheme of the method is
// recognised and calculated by the textbook method (with the verdict); any network also gets the
// general circuit calculation: total resistance and the share of the network current through
// every detonator. A network outside the method is labelled "вне методики", with no verdict.
Report reportNetwork(const Catalog& catalog, const EvsDocument& doc);
Report reportWood(const Catalog& catalog, const WoodInput& in, const StructResult& r, const Drawing& d);
Report reportSteel(const Catalog& catalog, const SteelInput& in, const StructResult& r, const Drawing& d);
Report reportMasonry(const Catalog& catalog, const MasonryInput& in, const StructResult& r, const Drawing& d);
Report reportCrater(const Catalog& catalog, const CraterInput& in, const SoilResult& r, const Drawing& d);
Report reportExternal(const Catalog& catalog, const ExternalInput& in, const SoilResult& r, const Drawing& d);
Report reportCamouflet(const Catalog& catalog, const CamoufletInput& in, const SoilResult& r, const Drawing& d);
// Special works: the caller passes the title and inputs (they differ for each work).
Report reportWork(const std::string& title, std::vector<ReportItem> inputs, const WorkResult& r);

}  // namespace pd
