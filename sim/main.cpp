#include "baconzero/application.hpp"
#include "sim_device.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {
struct Console : baconzero::Output { void write(const char* s) override { std::cout<<s; } };
bool sim_command(const std::string& line, baconzero::SimDevice& device) {
    std::istringstream input(line); std::string sim,op,arg,extra;
    input>>sim>>op>>arg;
    if (op=="battery" && !arg.empty() && !(input>>extra)) {
        unsigned mv{}; std::istringstream n(arg);
        if (arg.front()!='-' && n>>mv && n.eof() && mv<=65535) { device.set_battery(static_cast<std::uint16_t>(mv)); std::cout<<"OK\n"; return true; }
    }
    if (op=="tag" && !arg.empty() && !(input>>extra)) {
        baconzero::TypeATag tag{};
        if (arg=="none") { device.set_tag(tag); std::cout<<"OK\n"; return true; }
        if (arg.size()==8 || arg.size()==14 || arg.size()==20) {
            tag.uid_size=static_cast<std::uint8_t>(arg.size()/2); tag.atqa=4; tag.sak=8;
            for (std::size_t i=0;i<tag.uid_size;++i) {
                auto nibble=[](char c)->int { if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1; };
                int a=nibble(arg[2*i]),b=nibble(arg[2*i+1]);
                if(a<0||b<0) {std::cout<<"ERROR invalid UID\n";return false;}
                tag.uid[i]=static_cast<std::uint8_t>((a<<4)|b);
            }
            device.set_tag(tag); std::cout<<"OK\n"; return true;
        }
    }
    std::cout<<"ERROR simulator commands: sim battery <mV> | sim tag <UID hex|none>\n";return false;
}
}
int main(int argc,char** argv) {
    std::ifstream file; std::istream* input=&std::cin; bool script=false;
    if(argc==3 && std::string(argv[1])=="--script") {
        file.open(argv[2]); if(!file){std::cerr<<"Cannot open script\n";return 2;} input=&file;script=true;
    } else if(argc!=1) {std::cerr<<"Usage: baconzero [--script FILE]\n";return 2;}
    baconzero::SimDevice device; baconzero::Application app(device); Console console;
    if(!script) std::cout<<"BaconZero v1 desktop simulator. Type help or quit.\nSimulator: sim battery <mV>, sim tag <UID hex|none>.\n";
    std::string line; bool success=true;
    while(std::getline(*input,line)) {
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        const auto start=line.find_first_not_of(" \t");
        if(start==std::string::npos||line[start]=='#') continue;
        line.erase(0,start);
        if(line=="quit"||line=="exit")break;
        if(script)std::cout<<"> "<<line<<'\n';
        if(line.size()>baconzero::Application::max_line) { std::cout<<"ERROR command too long\n";success=false;continue; }
        if(line.find('\0')!=std::string::npos) { std::cout<<"ERROR invalid byte; line discarded\n";success=false;continue; }
        bool ok=line.rfind("sim ",0)==0 ? sim_command(line,device) : app.execute(line.c_str(),console);
        success=ok&&success;
    }
    return success ? 0 : 1;
}
