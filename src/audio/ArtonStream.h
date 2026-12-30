#pragma once
#include <string>
namespace audio {
// A display/routing key only. Never use stream metadata to grant device access.
inline std::string streamKey(const std::string& executable, const std::string& appId) {
    constexpr char prefix[]="org.arton.android.";
    constexpr size_t begin=sizeof(prefix)-1;
    if ((executable!="pacat" && executable!="paplay") ||
        appId.compare(0,begin,prefix)!=0 || appId.size()>begin+220)
        return executable;
    bool first=true,dotted=false;
    for(size_t i=begin;i<appId.size();++i) {
        char c=appId[i];
        if (c=='.' && !first) {first=true;dotted=true;continue;}
        if (!(('A'<=c && c<='Z') || ('a'<=c && c<='z') ||
              (!first && (c=='_' || ('0'<=c && c<='9')))))return executable;
        first=false;
    }
    return dotted && !first ? appId : executable;
}
}
