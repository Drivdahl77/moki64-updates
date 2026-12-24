"""Compile the actual DIR filename renderer against captured output."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
function=(root/'kernel/storage_shell.inc').read_text().splitlines()[0]
source=r'''#include <cstdint>
#include <string>
#include <cassert>
std::string output;
void say(const char*s){output+=s;}
'''+function+r'''
int main(){display_name("joe.txt");assert(output=="joe.txt");output.clear();
display_name("\xc3\xa9.txt");assert(output=="[C3][A9].txt");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(source)
 subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS DIR renderer: ASCII unchanged; UTF-8 bytes visibly and exactly escaped')
