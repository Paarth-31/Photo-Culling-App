#pragma once
#include<string>

//Enum class for type safety - no implicit int conversion.
//Every switch on Tag must be exhaustive; the compiler will warn on the new values.

enum class Tag{
    Untagged,
    Keep,
    Reject,
    Maybe
};

//Convert Tag to its CSV/display string.
//No default: case - forces a compiler warning if a new Tag value is added without updating this function(closed-world exhaustiveness check).
inline std::string tagToString(Tag tag){
    switch(tag){
        case Tag::Keep: return "KEEP";
        case Tag::Reject: return "REJECT";
        case Tag::Maybe: return "MAYBE";
        case Tag::Untagged: return "UNTAGGED";
    }
    return "UNTAGGED";
}

inline Tag charToTag(char c){
    switch(c){
        case 'k': case 'K': return Tag::Keep;
        case 'r': case 'R': return Tag::Reject;
        case 'm': case 'M': return Tag::Maybe;
        default: return Tag::Untagged;
    }
}