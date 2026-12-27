// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef VAAPIVIDEO_MEDIAPLAYER_PLAYLIST_URL_H
#define VAAPIVIDEO_MEDIAPLAYER_PLAYLIST_URL_H
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace playlist_url {
// Keep the exact source for playback and bookmarks, but never derive a public
// label or diagnostic from a URL: provider credentials may be in ANY component.
[[nodiscard]] inline auto HasScheme(std::string_view value) -> bool {
    const auto colon=value.find(':');
    if(colon==0||colon==value.npos)return false;
    const auto alpha=[](char c) -> bool {return (c>='a'&&c<='z')||(c>='A'&&c<='Z');};
    return alpha(value.front())&&std::all_of(value.substr(1,colon-1).begin(),value.substr(1,colon-1).end(),[&](char c) -> bool {
        return alpha(c)||(c>='0'&&c<='9')||c=='+'||c=='-'||c=='.';
    });
}
[[nodiscard]] inline auto Display(std::string_view source) -> std::string {
    return HasScheme(source)?"Network stream":std::string(source);
}
[[nodiscard]] inline auto IsHttp(std::string_view value) -> bool {
    const auto pos=value.find("://");
    if(pos==value.npos)return false;
    std::string scheme(value.substr(0,pos));
    for(auto &c:scheme)if(c>='A'&&c<='Z')c=char(c+('a'-'A'));
    return scheme=="http"||scheme=="https";
}
// RFC-style dot segment removal only for relative references. Do not rewrite
// absolute/signed source URLs or percent-encoded segments.
[[nodiscard]] inline auto RemoveDotSegments(std::string_view path) -> std::string {
    std::vector<std::string_view> segments;
    const bool trailing=path.ends_with("/.")||path.ends_with("/..");
    if(path.starts_with('/'))path.remove_prefix(1);
    while(true){
        const auto end=path.find('/');
        const auto part=path.substr(0,end);
        if(part==".."){if(!segments.empty())segments.pop_back();}
        else if(part!=".")segments.push_back(part);
        if(end==path.npos)break;
        path.remove_prefix(end+1);
    }
    std::string out="/";
    for(size_t i=0;i<segments.size();++i){if(i)out+='/';out+=segments[i];}
    if(trailing&&!out.ends_with('/'))out+='/';
    return out;
}
// Use the effective HTTP location after a redirect. A network-path reference
// replaces the authority, never forwards userinfo from the prior authority.
[[nodiscard]] inline auto Resolve(std::string_view base,std::string_view row) -> std::string {
    if((HasScheme(row)&&row.find("://")!=row.npos)||!IsHttp(base))return std::string(row);
    const auto schemeEnd=base.find("://");
    if(row.starts_with("//"))return std::string(base.substr(0,schemeEnd+1))+std::string(row);
    const auto authorityEnd=base.find_first_of("/?#",schemeEnd+3);
    const auto authority=base.substr(0,authorityEnd);
    auto rest=authorityEnd==base.npos?std::string_view{}:base.substr(authorityEnd);
    rest=rest.substr(0,rest.find('#'));
    auto basePath=rest.substr(0,rest.find('?'));
    if(basePath.empty())basePath="/";
    if(row.empty())return std::string(authority)+std::string(rest.empty()?basePath:rest);
    if(row.front()=='#')return std::string(authority)+std::string(rest.empty()?basePath:rest)+std::string(row);
    if(row.front()=='?')return std::string(authority)+std::string(basePath)+std::string(row);
    const auto suffix=row.find_first_of("?#");
    const auto rowPath=row.substr(0,suffix);
    const auto tail=suffix==row.npos?std::string_view{}:row.substr(suffix);
    const auto combined=rowPath.starts_with('/')?std::string(rowPath):
        std::string(basePath.substr(0,basePath.rfind('/')+1))+std::string(rowPath);
    return std::string(authority)+RemoveDotSegments(combined)+std::string(tail);
}
} // namespace playlist_url
#endif // VAAPIVIDEO_MEDIAPLAYER_PLAYLIST_URL_H
