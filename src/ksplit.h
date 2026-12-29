// Splits kernels.cu into one source text per kernel, each with only the code that kernel uses, so that the kernels can be compiled side by side and an edit only
// recompiles the ones it touches. It works on names: a kernel gets every top-level piece whose name it mentions, directly or through other pieces. Too much is
// harmless; too little does not compile, and then the caller compiles the whole file. Pieces stay in order, comments are dropped. An empty result means: not understood.
#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cstring>
#include <cctype>
namespace ksplit {
using std::string; using std::vector;
struct Piece { string text,kernel; vector<string> names; std::set<string> ids; bool always=false; };
inline bool idc(char c){ return isalnum((unsigned char)c)||c=='_'; }
inline vector<string> idsOf(const string&t){ vector<string> v; for(size_t i=0;i<t.size();){ if(t[i]=='"'){ for(i++;i<t.size()&&t[i]!='"';i++) if(t[i]=='\\') i++; i++; } else if(isdigit((unsigned char)t[i])){ while(i<t.size()&&(idc(t[i])||t[i]=='.')) i++; } else if(idc(t[i])){ size_t j=i; while(j<t.size()&&idc(t[j])) j++; v.push_back(t.substr(i,j-i)); i=j; } else i++; } return v; }
inline string noComments(const string&s){ string o; for(size_t i=0;i<s.size();){ if(s[i]=='\r'){ i++; continue; } if(s[i]=='"'||s[i]=='\''){ const char q=s[i]; o+=s[i++]; while(i<s.size()&&s[i]!=q){ if(s[i]=='\\'&&i+1<s.size()) o+=s[i++]; o+=s[i++]; } if(i<s.size()) o+=s[i++]; } else if(!s.compare(i,2,"//")){ while(i<s.size()&&s[i]!='\n') i++; } else if(!s.compare(i,2,"/*")){ i=s.find("*/",i); if(i==string::npos) break; i+=2; o+=' '; } else o+=s[i++]; } return o; }
inline bool describe(Piece&p,const std::map<string,string>&macros){ // finds out what a finished piece defines
    const string&t=p.text; for(auto&x:idsOf(t)) p.ids.insert(x);
    size_t b=0; int par=0; string flat,head; { int d=0; for(char c:t){ if(c=='{') d++; if(!d) flat+=c; if(c=='}') d--; } } // flat: without the contents of braces
    b=t.find('{'); head=t.substr(0,b); vector<string> h=idsOf(head); if(h.empty()) return true; size_t k=0; while(k<h.size()&&h[k]=="template") k++;
    const auto has=[&](const char*w){ for(auto&x:h) if(x==w) return true; return false; };
    const size_t h0=t.find(h[0])+h[0].size(); if(macros.count(h[0])&&h0<t.size()&&t[h0]=='('){ /* a macro call that defines something */ const string&m=macros.at(h[0]); auto v=idsOf(m); for(size_t i=0;i+1<v.size();i++) if(v[i]=="struct") p.names.push_back(v[i+1]); if(p.names.empty()) p.always=true; return true; }
    if(h[0]=="typedef"){ p.names.push_back(idsOf(flat).back()); return true; }
    if(h[0]=="enum"){ p.names=idsOf(t); return true; }
    size_t e=head.find_last_not_of(" \n\t;"); if(e!=string::npos&&head[e]==')'){ int d=0; size_t i=e; for(;;i--){ if(head[i]==')') d++; if(head[i]=='('&&!--d) break; if(!i) return false; } while(i&&!idc(head[i-1])) i--; size_t j=i; while(i&&idc(head[i-1])) i--; if(i==j) return false; p.names.push_back(head.substr(i,j-i)); if(has("__global__")) p.kernel=p.names[0]; return true; }
    size_t s=string::npos; { int a=0; for(size_t i=0;i<head.size();i++){ if(head[i]=='<') a++; else if(head[i]=='>') a--; else if(!a&&!head.compare(i,7,"struct ")){ s=i+7; break; } } }
    if(s!=string::npos){ string r=head.substr(s); if(!r.compare(0,8,"alignas(")) r=r.substr(r.find(')')+1); auto v=idsOf(r); if(v.empty()) return false; p.names.push_back(v[0]); return true; }
    for(size_t i=0;i<flat.size();){ if(flat[i]=='['||flat[i]=='('){ par++; i++; } else if(flat[i]==']'||flat[i]==')'){ par--; i++; } else if(idc(flat[i])){ size_t j=i; while(j<flat.size()&&idc(flat[j])) j++; size_t n=flat.find_first_not_of(" \n\t",j); if(!par&&n!=string::npos&&strchr("[=,;",flat[n])&&!isdigit((unsigned char)flat[i])) p.names.push_back(flat.substr(i,j-i)); i=j; } else i++; } // variables
    return !p.names.empty(); }
inline std::map<string,string> split(const string&src,int bd,int arch){ const std::map<string,string> none; const string s=noComments(src); vector<Piece> P; std::map<string,string> macros; vector<int> cond; // cond: 1 this branch is taken, 0 not
    Piece cur; int br=0,par=0; bool bad=false,fun=false; auto done=[&]{ if(cur.text.find_first_not_of(" \n\t;")!=string::npos){ if(!describe(cur,macros)) bad=true; cur.text+='\n'; P.push_back(cur); } cur=Piece(); fun=false; };
    for(size_t i=0;i<s.size()&&!bad;){ size_t e=s.find('\n',i); if(e==string::npos) e=s.size(); string l=s.substr(i,e-i); i=e+1; const size_t f=l.find_first_not_of(" \t"); if(f==string::npos) continue;
        if(l[f]=='#'){ auto w=idsOf(l); if(w.empty()||l.back()=='\\') return none; const string d=w[0];
            if(d=="if"){ int v; char op[3]={0}; string c=l.substr(l.find("if")+2); size_t a=c.find_first_not_of(' '); c=a==string::npos?"":c.substr(a); int val; if(sscanf(c.c_str(),"BD%2[=<>]%d",op,&v)==2) val=bd; else if(sscanf(c.c_str(),"__CUDA_ARCH__%2[=<>]%d",op,&v)==2) val=arch*10; else return none; if(c.find_first_of("&|(")!=string::npos) return none;
                const string o=op; int r; if(o=="==") r=val==v; else if(o==">") r=val>v; else if(o==">=") r=val>=v; else if(o=="<") r=val<v; else if(o=="<=") r=val<=v; else return none; cond.push_back(r); continue; }
            if(d=="else"){ if(cond.empty()) return none; cond.back()=!cond.back(); continue; } if(d=="endif"){ if(cond.empty()) return none; cond.pop_back(); continue; }
            bool on=true; for(int c:cond) on&=c!=0; if(!on) continue;
            if(d=="define"||d=="undef"){ if(w.size()<2) return none; if(cur.text.find_first_not_of(" \n\t")!=string::npos){ cur.text+='\n'+l+'\n'; continue; } /* in the middle of a table: stays there */ Piece m; m.text=l+'\n'; for(auto&x:w) m.ids.insert(x); if(d=="define"){ m.names.push_back(w[1]); macros[w[1]]=l; for(size_t h=l.find("##");h!=string::npos;h=l.find("##",h+2)){ size_t j=h; while(j&&idc(l[j-1])) j--; m.ids.insert(l.substr(j,h-j)+"##"); } } else m.always=true; P.push_back(m); continue; }
            if(d=="include"){ Piece m; m.text=l+'\n'; m.always=true; P.push_back(m); continue; } if(d!="pragma") return none; cur.text+='\n'+l+'\n'; continue; }
        bool on=true; for(int c:cond) on&=c!=0; if(!on) continue;
        for(size_t j=0;j<l.size()&&!bad;j++){ const char c=l[j]; if(c=='"'||c=='\''){ cur.text+=c; for(j++;j<l.size()&&l[j]!=c;j++){ if(l[j]=='\\'&&j+1<l.size()) cur.text+=l[j++]; cur.text+=l[j]; } cur.text+=c; continue; }
            if(c=='{'&&!br&&!par){ size_t q=cur.text.find_last_not_of(" \n\t"); fun=q!=string::npos&&cur.text[q]==')'; }
            cur.text+=c; if(c=='{') br++; else if(c=='}') br--; else if(c=='(') par++; else if(c==')') par--; if(br<0||par<0) return none;
            if(br||par) continue; if(c==';'||(c=='}'&&fun)) done(); else if(c==')'){ auto w=idsOf(cur.text); if(!w.empty()&&macros.count(w[0])){ size_t a=cur.text.find(w[0])+w[0].size(); if(a<cur.text.size()&&cur.text[a]=='(') done(); } } }
        cur.text+='\n'; }
    if(bad||br||par||!cond.empty()||cur.text.find_first_not_of(" \n\t")!=string::npos) return none;
    std::map<string,vector<int>> by; for(size_t i=0;i<P.size();i++) for(auto&n:P[i].names) by[n].push_back((int)i);
    std::map<string,string> out; for(size_t k=0;k<P.size();k++) if(!P[k].kernel.empty()){ vector<char> use(P.size(),0); vector<int> todo; auto add=[&](int i){ if(!use[i]){ use[i]=1; todo.push_back(i); } }; add((int)k); for(size_t i=0;i<P.size();i++) if(P[i].always) add((int)i);
        while(!todo.empty()){ const int i=todo.back(); todo.pop_back(); for(auto&x:P[i].ids){ if(x.size()>2&&!x.compare(x.size()-2,2,"##")){ const string a=x.substr(0,x.size()-2); for(auto it=by.lower_bound(a);it!=by.end()&&!it->first.compare(0,a.size(),a);++it) for(int j:it->second) if(P[j].kernel.empty()) add(j); continue; } auto it=by.find(x); if(it!=by.end()) for(int j:it->second) if(P[j].kernel.empty()) add(j); } }
        string t; for(size_t i=0;i<P.size();i++) if(use[i]) t+=P[i].text; if(!out.emplace(P[k].kernel,t).second) return none; }
    return out; }
}
