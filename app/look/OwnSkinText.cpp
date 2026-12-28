#include "../about/Build.h"
#include "../synth/ToText.h"
#include "OwnSkin.h"
#include "Skins.h"
#include "songfile/format/ColourText.h"
#include "songfile/format/JsonWriter.h"
#include "songfile/format/SoundReader.h"

namespace iconsequence::look {

namespace {
struct ColourField {
    std::string_view name;
    std::optional<juce::Colour> OwnSkin::* value;
};
constexpr std::array colourFields{ColourField{"background", &OwnSkin::background},
                                  ColourField{"panels", &OwnSkin::panels},
                                  ColourField{"buttons", &OwnSkin::buttons},
                                  ColourField{"words", &OwnSkin::words},
                                  ColourField{"on", &OwnSkin::on},
                                  ColourField{"record", &OwnSkin::record},
                                  ColourField{"automation", &OwnSkin::automation},
                                  ColourField{"automationPage", &OwnSkin::automationPage}};

struct NumberField {
    std::string_view name;
    std::optional<int> OwnSkin::* value;
    int highest;
};
constexpr std::array noteFields{
    NumberField{"firstHue", &OwnSkin::firstHue, 359}, NumberField{"lastHue", &OwnSkin::lastHue, 359},
    NumberField{"darkest", &OwnSkin::darkest, 100}, NumberField{"brightest", &OwnSkin::brightest, 100},
    NumberField{"saturation", &OwnSkin::saturation, 100}};
constexpr std::array instrumentFields{NumberField{"strength", &OwnSkin::strength, 100}};

void write(JsonWriter& json, std::string_view name, std::string_view value)
{
    json.name(name);
    json.text(value);
}

template <typename Fields>
void writeNumbers(JsonWriter& json, std::string_view group, const Fields& fields, const OwnSkin& skin)
{
    json.name(group);
    json.beginObject();
    for (const auto& field : fields)
        if (const auto& value = skin.*field.value) {
            json.name(field.name);
            json.whole(*value);
        }
    json.endObject();
}

void readNumbers(FieldReader reader, std::span<const NumberField> fields, OwnSkin& skin, FileNotes& notes,
                 const std::string& part)
{
    for (const auto& field : fields)
        if (reader.has(field.name))
            skin.*field.value = reader.nearest(field.name, 0, field.highest);
    notes.add(part, reader);
}

// The ends of the slider cannot pass each other, so those in a file must not either.
void putBrightnessInOrder(OwnSkin& skin)
{
    const auto shown = filledIn(skin);
    if (*shown.darkest > *shown.brightest) {
        skin.darkest = shown.brightest;
        skin.brightest = shown.darkest;
    }
}
} // namespace

std::string skinToText(const OwnSkin& skin)
{
    JsonWriter json;
    json.beginObject();
    write(json, "format", skinFile.format);
    json.name("formatVersion");
    json.whole(skin.automation || skin.automationPage ? skinFile.version : skinFile.plainVersion);
    json.name("oldestReader");
    json.whole(skinFile.oldestReader);
    write(json, "savedBy", std::string{neutralName} + " " + thisBuild().version.toStdString());

    json.name("skin");
    json.beginObject();
    write(json, "name", skin.name.toStdString());
    write(json, "madeFrom", skin.madeFrom.toStdString());
    json.name("colours");
    json.beginObject();
    for (const auto& field : colourFields)
        if (const auto& colour = skin.*field.value)
            write(json, field.name, colourText({colour->getRed(), colour->getGreen(), colour->getBlue()}));
    json.endObject();
    writeNumbers(json, "notes", noteFields, skin);
    writeNumbers(json, "instruments", instrumentFields, skin);
    json.endObject();
    json.endObject();
    return std::move(json).take();
}

Result<OpenedSkin> skinFromText(std::string_view text)
{
    std::optional<Error> error;
    const auto tree = readTree(text, skinFile, error);
    if (!tree)
        return *error;
    FieldReader file(tree->root(), {"format", "formatVersion", "oldestReader", "savedBy", "skin"});
    FileNotes notes;
    if (const auto refused = readHead(file, skinFile, notes))
        return *refused;
    const auto source = file.object("skin");
    if (!source.exists())
        return damagedFile(skinFile);

    OwnSkin skin;
    FieldReader fields(source, {"name", "madeFrom", "colours", "notes", "instruments"});
    skin.name = toText(fields.text("name", OwnSkin::longestName, "")).trim();
    if (skin.name.isEmpty())
        skin.name = "Own skin";
    skin.madeFrom = toText(fields.text("madeFrom", OwnSkin::longestName, "RibBit"));
    FieldReader colours(fields.object("colours"),
                        {"background", "panels", "buttons", "words", "on", "record", "automation", "automationPage"});
    for (const auto& field : colourFields)
        if (const auto colour = colours.colour(field.name))
            skin.*field.value = juce::Colour{colour->red, colour->green, colour->blue};
    readNumbers({fields.object("notes"), {"firstHue", "lastHue", "darkest", "brightest", "saturation"}}, noteFields,
                skin, notes, "The notes");
    readNumbers({fields.object("instruments"), {"strength"}}, instrumentFields, skin, notes, "The instruments");
    putBrightnessInOrder(skin);

    if (readyMadeSkin(skin.madeFrom) == nullptr) {
        NameList newer;
        newer.add("madeFrom");
        notes.addNewer("The skin", newer);
    }
    notes.add("The file", file);
    notes.add("The skin", fields);
    notes.add("The colours", colours);
    return OpenedSkin{std::move(skin), std::move(notes.report)};
}

} // namespace iconsequence::look
