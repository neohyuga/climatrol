#include "places.h"

#include <stddef.h>

/* Where each map is (LevelID_*, in order), as the retranslation spells it (work/glossary.md there). The floors
 * are the disassembly's labels. Naval, Menobe, Ikuto and Guaron are not in the glossary: their labels too. */
static const char *const places[] = {
    "Motavia", "Skure, B2", "Skure, B1", "Dezolis", "Paseo", "Arimaya", "Optano", "Zema", "Kueris", "Piata",
    "Aukbal", "Zosa", "Ryuon", "Paseo tube", "Darum tube", "Locked tube", "Esper Mansion, B1",
    "Esper Mansion, 1st floor", "Uzo", "Underwater passage", "Crevice, B2", "Crevice, B1",
    "Crevice, ground floor", "Shuren, ground floor", "Shuren, 1st floor", "Shuren, 2nd floor",
    "Shuren, 3rd floor", "Nido, ground floor", "Nido, 1st floor", "Nido, 2nd floor", "Roron, 5th floor",
    "Roron, 4th floor", "Roron, 3rd floor", "Roron, 2nd floor", "Roron, 1st floor", "Roron, ground floor",
    "Yellow Dam, ground floor", "Yellow Dam, 1st floor", "Yellow Dam, 2nd floor", "Yellow Dam, 3rd floor",
    "Red Dam, ground floor", "Red Dam, 1st floor", "Red Dam, 2nd floor", "Blue Dam, ground floor",
    "Blue Dam, 1st floor", "Blue Dam, 2nd floor", "Blue Dam, 3rd floor", "Blue Dam, 4th floor",
    "Green Dam, ground floor", "Green Dam, 1st floor", "Biosystem, B1", "Biosystem, ground floor",
    "Biosystem, 1st floor", "Biosystem, 2nd floor", "AMeDAS, ground floor", "AMeDAS, 1st floor",
    "AMeDAS, 2nd floor", "AMeDAS, 3rd floor", "AMeDAS, 4th floor", "AMeDAS, 5th floor", "AMeDAS, 6th floor",
    "AMeDAS, 7th floor", "Control Tower, ground floor", "Control Tower, 1st floor", "Zema tube", "Gaira",
    "Gaira", "Naval, ground floor", "Naval, 1st floor", "Naval, 2nd floor", "Naval, 3rd floor",
    "Naval, 4th floor", "Menobe, ground floor", "Menobe, 1st floor", "Menobe, 2nd floor", "Menobe, 3rd floor",
    "Ikuto, B6", "Ikuto, B5", "Ikuto, B4", "Ikuto, B3", "Ikuto, B2", "Ikuto, B1", "Ikuto, ground floor",
    "Guaron, ground floor", "Guaron, 1st floor", "Guaron, 2nd floor", "Guaron, 3rd floor",
    "Guaron, 4th floor", "Guaron, 5th floor", "Guaron, 6th floor", "Guaron, 7th floor", "Guaron, 8th floor",
    "Guaron, 9th floor", "Guaron, 10th floor", "Guaron, 11th floor", "Guaron, 12th floor",
    "Guaron, 13th floor", "Guaron, 14th floor", "Guaron, 15th floor", "Noah, ground floor", "Noah, 1st floor",
};

const char *clim_place_name(unsigned level) {
    return level < sizeof places / sizeof places[0] ? places[level] : NULL;
}
