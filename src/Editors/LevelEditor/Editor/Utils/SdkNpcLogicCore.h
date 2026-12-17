#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace SdkNpcCore
{
using Text = std::string;
using View = std::string_view;
inline constexpr View WalkerMarker = "; NetAnomaly SDK walker v1\n";
inline View Trim(View s)
{
    size_t i=s.find_first_not_of(" \t\r\n");
    if (i==View::npos) return {};
    return s.substr(i,s.find_last_not_of(" \t\r\n")-i+1);
}
inline bool Token(View text)
{
    if (text.empty() || text.size()>120) return false;
    return std::all_of(text.begin(), text.end(), [](char c){
        return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-';
    });
}
inline bool ConfigPath(View s)
{
    if (s.empty() || s.size()>200 || !s.ends_with(".ltx")) return false;
    s.remove_suffix(4);
    while (!s.empty()) {
        auto sep=s.find_first_of("\\/");
        if (!Token(s.substr(0,sep))) return false;
        if (sep==View::npos) return true;
        s.remove_prefix(sep+1);
    }
    return false;
}
inline Text Walker(View walk, View look, View moving, View standing)
{
    if (!Token(walk) || (!look.empty() && (!Token(look) || look==walk)) ||
        !Token(moving) || !Token(standing)) return {};
    Text out(WalkerMarker);
    out+="[logic]\nactive = walker@sdk_route\n\n[walker@sdk_route]\npath_walk = ";
    out+=walk;
    if (!look.empty()) { out+="\npath_look = "; out+=look; }
    out+="\ndef_state_moving = "; out+=moving;
    out+="\ndef_state_standing = "; out+=standing; out+='\n';
    return out;
}
inline bool OwnWalker(View s) { return s.starts_with(WalkerMarker); }

// Patches a literal section; retains every unrelated byte, all comments and
// existing newline convention. Refuses duplicates and inherited smart sections.
inline std::optional<Text> Patch(View ini, View wanted, View key, View newValue,
    bool addIfMissing, bool rejectIncludes)
{
    if (ini.size()>512*1024 || ini.find('\0')!=View::npos) return {};
    size_t sectionCount=0, matches=0, insert=View::npos, valueBegin=0, valueEnd=0;
    bool active=false;
    for (size_t p=0; p<ini.size();) {
        auto end=ini.find('\n',p);
        if (end==View::npos) end=ini.size();
        auto line=ini.substr(p,end-p);
        auto useful=Trim(line.substr(0,line.find(';')));
        if (p==0 && useful.starts_with("\xEF\xBB\xBF")) useful=Trim(useful.substr(3));
        if (rejectIncludes && useful.starts_with("#include")) return {};
        if (useful.starts_with('[')) {
            if (active) insert=p;
            active=false;
            const size_t close=useful.find(']');
            if (close!=View::npos && Trim(useful.substr(1,close-1))==wanted) {
                if (!Trim(useful.substr(close+1)).empty()) return {};
                ++sectionCount; active=true;
            }
        } else if (active) {
            const size_t eq=line.find('=');
            if (!useful.empty() && eq!=View::npos && Trim(line.substr(0,eq))==key) {
                ++matches;
                auto remainder=line.substr(eq+1);
                auto value=Trim(remainder.substr(0,remainder.find(';')));
                if (value.empty()) return {};
                valueBegin=p+(value.data()-line.data());
                valueEnd=valueBegin+value.size();
            }
        }
        p=end<ini.size()?end+1:end;
    }
    if (sectionCount!=1 || matches>1) return {};
    Text out(ini);
    if (matches==1) {
        out.replace(valueBegin,valueEnd-valueBegin,newValue);
        return out;
    }
    if (!addIfMissing) return {};
    if (insert==View::npos) insert=ini.size();
    View nl=ini.find("\r\n")!=View::npos?"\r\n":"\n";
    Text extra;
    if (insert && ini[insert-1]!='\n') extra+=nl;
    extra+=key; extra+=" = "; extra+=newValue; extra+=nl;
    out.insert(insert,extra);
    return out;
}
// Exact reader for the editor-controlled fields. Duplicate sections/keys are
// rejected by Patch before any write.
inline View Value(View ini, View wanted, View key)
{
    bool active=false;
    while (!ini.empty()){
        const auto n=ini.find('\n');
        auto line=ini.substr(0,n);
        ini=n==View::npos ? View{} : ini.substr(n+1);
        line=Trim(line.substr(0,line.find(';')));
        if (line.starts_with("\xEF\xBB\xBF")) line=Trim(line.substr(3));
        if (line.starts_with('[')) {
            auto k=line.find(']');
            active=k!=View::npos && Trim(line.substr(1,k-1))==wanted;
            continue;
        }
        auto eq=line.find('=');
        if (active && eq!=View::npos && Trim(line.substr(0,eq))==key) return Trim(line.substr(eq+1));
    }
    return {};
}
inline View Unquote(View s)
{
    return s.size()>1 && s.front()=='"' && s.back()=='"' ? s.substr(1,s.size()-2) : s;
}
inline float Number(View s,float fallback)
{
    if (s.empty()) return fallback;
    float val=0;
    auto parsed=std::from_chars(s.data(),s.data()+s.size(),val);
    return parsed.ec==std::errc{} && parsed.ptr==s.data()+s.size() && std::isfinite(val) ? val : fallback;
}
inline Text NumberText(float value)
{
    char s[32]{};
    auto p=std::to_chars(s,s+sizeof(s),value,std::chars_format::fixed,2);
    return p.ec==std::errc{}?Text(s,p.ptr):Text{};
}
}

