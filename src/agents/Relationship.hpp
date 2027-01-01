#pragma once

enum class RelationshipType {
    Parent,
    Child,
    Spouse,
    Partner,
    Sibling,
    ExtendedFamily,
    Roommate,
    Other,
    Guardian
};

enum class SupportObligation {
    None,
    Voluntary,
    Mandatory
};

// Directional, independent of household membership. Parent means personId
// is the parent of relatedPersonId. Support flows in the same direction.
struct Relationship {
    int personId = -1;
    int relatedPersonId = -1;
    RelationshipType type = RelationshipType::Other;
    SupportObligation supportObligation = SupportObligation::None;
};
