#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <vector>
#include <fstream>
#include <cstring>
#include "download.hpp"
extern "C" {
#include "thirdparty/puff.h"
}
namespace catalog {
static constexpr unsigned long ArchiveSize=65440867;
static constexpr unsigned long MaxExecutable=85000000;
static constexpr unsigned char sha[]={0x8b,0x5c,0x6e,0xbd,0x90,0x68,0x4e,0xa0,0x90,0x07,0x29,0xd9,0x55,0xeb,0x9a,0x42,0x65,0x57,0xb5,0xf8,0x8f,0xa0,0x57,0x72,0x40,0x4a,0xc7,0xbb,0xe8,0xe9,0xb5,0xcb};
std::filesystem::path appDir(){PWSTR p=nullptr;if(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_CREATE,nullptr,&p)!=S_OK || !p)return {};std::filesystem::path result=std::filesystem::path(p)/L"Pocket Chess";CoTaskMemFree(p);return result;}
struct Inet{HINTERNET h=nullptr;~Inet(){if(h)WinHttpCloseHandle(h);} operator HINTERNET()const{return h;}};
static std::wstring header(HINTERNET q,DWORD field){DWORD n=0;WinHttpQueryHeaders(q,field,WINHTTP_HEADER_NAME_BY_INDEX,nullptr,&n,WINHTTP_NO_HEADER_INDEX);if(n<sizeof(wchar_t) || n>32768)return {};
 std::wstring s(n/sizeof(wchar_t),0);if(!WinHttpQueryHeaders(q,field,WINHTTP_HEADER_NAME_BY_INDEX,s.data(),&n,WINHTTP_NO_HEADER_INDEX))return {};s.resize(wcslen(s.c_str()));return s;}
std::wstring download(const std::filesystem::path& path,const std::atomic<bool>& cancel,const Progress& update){
 Inet sess{WinHttpOpen(L"Pocket Chess Engine Catalog/1.1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
 if(!sess.h)sess.h=WinHttpOpen(L"Pocket Chess Engine Catalog/1.1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
 if(!sess.h)return L"Could not start a secure connection.";
 WinHttpSetTimeouts(sess,6000,8000,8000,8000);std::wstring url=source;
 auto deadline=GetTickCount64()+240000;
 for(int redirect=0;redirect<=3 && !cancel;redirect++){
  URL_COMPONENTS c{};c.dwStructSize=sizeof(c);c.dwHostNameLength=DWORD(-1);c.dwUrlPathLength=DWORD(-1);c.dwExtraInfoLength=DWORD(-1);c.dwUserNameLength=DWORD(-1);c.dwPasswordLength=DWORD(-1);
  if(!WinHttpCrackUrl(url.c_str(),(DWORD)url.size(),0,&c) || c.nScheme!=INTERNET_SCHEME_HTTPS || c.nPort!=443 || c.dwUserNameLength || c.dwPasswordLength)return L"The engine catalog returned an invalid download URL.";
  std::wstring host(c.lpszHostName,c.dwHostNameLength),target(c.lpszUrlPath,c.dwUrlPathLength);if(c.dwExtraInfoLength)target.append(c.lpszExtraInfo,c.dwExtraInfoLength);
  if(host!=L"github.com" && host!=L"release-assets.githubusercontent.com" && host!=L"objects.githubusercontent.com")return L"GitHub redirected the download to an unexpected host.";
  Inet con{WinHttpConnect(sess,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0)};if(!con.h)return L"Could not reach the engine catalog.";
  Inet q{WinHttpOpenRequest(con,L"GET",target.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};if(!q.h)return L"Could not open the engine download.";
  DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;if(!WinHttpSetOption(q,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy)))return L"Could not enforce the download's security checks.";
  if(!WinHttpSendRequest(q,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(q,nullptr))return cancel?L"Download canceled.":L"Could not reach GitHub. Check your connection and try again.";
  DWORD code=0,len=sizeof(code);if(!WinHttpQueryHeaders(q,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&code,&len,WINHTTP_NO_HEADER_INDEX))return L"The engine server sent an invalid response.";
  if(code==301||code==302||code==303||code==307||code==308){url=header(q,WINHTTP_QUERY_LOCATION);if(url.empty())return L"The download link did not resolve.";continue;}
  if(code!=200)return L"GitHub could not serve this download (HTTP "+std::to_wstring(code)+L").";
  std::ofstream out(path,std::ios::binary|std::ios::trunc);if(!out)return L"Could not write to the Pocket Chess engines folder.";
  DWORD n=0;unsigned long bytes=0;int last=-1;std::vector<char> block(65536);
  while(!cancel && GetTickCount64()<deadline){
   if(!WinHttpReadData(q,block.data(),(DWORD)block.size(),&n))return L"The download stopped before it finished.";
   if(!n)break;
   if(bytes+n>ArchiveSize)return L"Download did not match the trusted package size.";
   out.write(block.data(),n);if(!out)return L"Could not save the engine. Check disk space.";
   bytes+=n;int p=int(100ULL*bytes/ArchiveSize);if(p!=last){last=p;update(p,L"Downloading Stockfish...");}
  }
  out.close();if(cancel)return L"Download canceled.";if(bytes!=ArchiveSize || !out)return L"Download incomplete. Try again.";return {};
 }
 return cancel?L"Download canceled.":L"The download link redirected too many times.";
}
static bool trusted(const std::vector<unsigned char>& archive){
 BCRYPT_ALG_HANDLE a=nullptr;BCRYPT_HASH_HANDLE h=nullptr;DWORD n=0,obj=0;std::vector<unsigned char> state;std::array<unsigned char,32> got{};
 bool ok=BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0;
 if(ok)ok=BCryptGetProperty(a,BCRYPT_OBJECT_LENGTH,(PUCHAR)&obj,sizeof(obj),&n,0)==0 && obj>0 && obj<65536;
 if(ok){state.resize(obj);ok=BCryptCreateHash(a,&h,state.data(),obj,nullptr,0,0)==0;}
 if(ok)ok=BCryptHashData(h,(PUCHAR)archive.data(),(ULONG)archive.size(),0)==0 && BCryptFinishHash(h,got.data(),(ULONG)got.size(),0)==0;
 if(h)BCryptDestroyHash(h);if(a)BCryptCloseAlgorithmProvider(a,0);return ok && std::equal(got.begin(),got.end(),sha);
}
std::wstring unpack(const std::filesystem::path& path,const std::filesystem::path& output){
 std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file || file.tellg()!=ArchiveSize)return L"Engine archive size check failed.";
 file.seekg(0);std::vector<unsigned char> b(ArchiveSize);if(!file.read((char*)b.data(),b.size()) || !trusted(b))return L"SHA-256 check failed. Nothing was installed.";
 // Trust is pinned to one official archive. Never create directories or files named by ZIP entries.
 auto u16=[&](size_t p){return unsigned(b[p])|(unsigned(b[p+1])<<8);};
 auto u32=[&](size_t p){return uint32_t(u16(p))|(uint32_t(u16(p+2))<<16);};
 size_t end=b.size()-22,lo=end>65535?end-65535:0;while(end>lo && !(u32(end)==0x06054b50 && end+22+u16(end+20)==b.size()))end--;
 if(u32(end)!=0x06054b50 || u16(end+4) || u16(end+6))return L"Trusted archive did not have a supported ZIP directory.";
 size_t at=u32(end+16);unsigned entries=u16(end+10);
 for(unsigned i=0;i<entries;i++){
  if(at>end || end-at<46 || u32(at)!=0x02014b50)break;
  size_t nl=u16(at+28),extra=u16(at+30),comment=u16(at+32),q=at+46;
  if(nl+extra+comment>end-q)break;
  std::string name((const char*)b.data()+q,nl),pathName="stockfish/stockfish-windows-x86-64.exe";
  if(name==pathName){
   size_t p=u32(at+42);unsigned long compressed=u32(at+20),length=u32(at+24),method=u16(at+10);
   if(p>end || end-p<30 || u32(p)!=0x04034b50 || (u16(at+8)&1) || length<512 || length>MaxExecutable)break;
   size_t data=p+30+u16(p+26)+u16(p+28);if(data>end || compressed>end-data)break;
   std::vector<unsigned char> bin(length);
   if(method==8){auto n=length,m=compressed;if(puff(bin.data(),&n,b.data()+data,&m)!=0 || n!=length || m!=compressed)return L"Could not unpack the verified engine.";}
   else if(method==0 && compressed==length)std::copy_n(b.begin()+data,length,bin.begin());else break;
   if(bin[0]!='M' || bin[1]!='Z')return L"The verified package did not contain a Windows executable.";
   std::ofstream out(output,std::ios::binary|std::ios::trunc);if(!out || !out.write((const char*)bin.data(),length))return L"Could not save the engine executable.";out.close();return out?L"":L"Could not finish saving the engine executable.";
  }
  at=q+nl+extra+comment;
 }
 return L"The verified archive did not contain the expected Windows engine.";
}
}
