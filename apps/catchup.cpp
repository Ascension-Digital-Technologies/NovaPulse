#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

namespace {
struct Options { std::string walDir="data"; uint16_t validator=0; uint64_t fromBatch=0; uint64_t toBatch=0; std::string out=""; };
std::vector<std::string> Split(const std::string& s, char sep){ std::vector<std::string> v; std::string p; std::istringstream in(s); while(std::getline(in,p,sep)) v.push_back(p); return v; }
Options Parse(int argc,char** argv){ Options o; for(int i=1;i<argc;++i){ std::string a=argv[i]; auto need=[&](const char* n){ if(i+1>=argc) throw std::runtime_error(std::string("missing value for ")+n); return std::string(argv[++i]);}; if(a=="--wal-dir") o.walDir=need("--wal-dir"); else if(a=="--validator") o.validator=(uint16_t)std::stoul(need("--validator")); else if(a=="--from-batch") o.fromBatch=std::stoull(need("--from-batch")); else if(a=="--to-batch") o.toBatch=std::stoull(need("--to-batch")); else if(a=="--out") o.out=need("--out"); else if(a=="--help"){ std::cout << "novacatchup --wal-dir data --validator 3 --from-batch 0 --to-batch 1000 --out reports/catchup_plan.txt\n"; std::exit(0);} else throw std::runtime_error("unknown argument: "+a);} if(o.out.empty()) o.out=o.walDir+"/validator-"+std::to_string(o.validator)+"-catchup-plan.txt"; return o; }
}
int main(int argc,char** argv){ try{ Options o=Parse(argc,argv); const std::string prefix=o.walDir+"/validator-"+std::to_string(o.validator)+"-"; std::unordered_set<uint64_t> have; uint64_t maxBatch=0, certLines=0; std::ifstream certs(prefix+"certs.wal"); std::string line; while(std::getline(certs,line)){ if(line.empty()) continue; auto p=Split(line,','); if(p.size()<2) continue; uint64_t b=std::stoull(p[1]); have.insert(b); maxBatch=std::max(maxBatch,b); ++certLines; } if(o.toBatch==0) o.toBatch=maxBatch; std::vector<std::pair<uint64_t,uint64_t>> ranges; uint64_t start=0; bool open=false; for(uint64_t b=o.fromBatch; b<=o.toBatch && b<UINT64_MAX; ++b){ bool missing=have.find(b)==have.end(); if(missing && !open){ start=b; open=true; } if((!missing || b==o.toBatch) && open){ uint64_t end=missing && b==o.toBatch ? b : b-1; ranges.push_back({start,end}); open=false; }} auto parent=std::filesystem::path(o.out).parent_path(); if(!parent.empty()) std::filesystem::create_directories(parent); std::ofstream out(o.out); out << "version=4.6.0\nvalidator="<<o.validator<<"\nfrom_batch="<<o.fromBatch<<"\nto_batch="<<o.toBatch<<"\ncerts_seen="<<certLines<<"\nmissing_ranges="<<ranges.size()<<"\n"; for(auto r:ranges) out << "CertRangeRequest,"<<r.first<<","<<r.second<<"\n"; std::cout << "NovaPulse catchup planner v4.6.0\n"; std::cout << "validator        "<<o.validator<<"\n"; std::cout << "certs_seen       "<<certLines<<"\n"; std::cout << "target_range     "<<o.fromBatch<<"-"<<o.toBatch<<"\n"; std::cout << "missing_ranges   "<<ranges.size()<<"\n"; std::cout << "output           "<<o.out<<"\n"; std::cout << "status           PASS\n"; return 0; }catch(const std::exception& e){ std::cerr << "novacatchup error: "<<e.what()<<"\n"; return 1; }}
