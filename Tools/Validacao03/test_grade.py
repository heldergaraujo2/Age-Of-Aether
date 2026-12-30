"""Compila o mesmo algoritmo C++ da loja, sem precisar abrir o editor."""
from pathlib import Path
import json
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "Config" / "AoaGameData"
CPP = r"""
#include "AoaMerchantGrid.h"
#include <cassert>
#include <iostream>
#include <random>
#include <vector>
struct Check {
    AoaMerchantGrid::Page page;
    bool cells[8][8] = {};
    bool place(int w, int h) {
        int x=-1,y=-1;
        if(!page.Place(w,h,x,y)) return false;
        assert(x>=0 && y>=0 && x+w<=8 && y+h<=8);
        for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++) {
            assert(!cells[j][i]); cells[j][i]=true;
        }
        return true;
    }
};
int main(){
    int x=0, y=0;
    Check edge;
    assert(!edge.page.Place(0,1,x,y) && !edge.page.Place(9,1,x,y));
    assert(edge.place(8,8) && !edge.place(1,1));
    int count=0, w,h,n,shops=0;
    while(std::cin>>n){
        std::vector<Check> pages(1);
        for (int i=0;i<n;i++) {
            assert(std::cin>>w>>h);
            size_t j=0;
            while(j<pages.size()&&!pages[j].place(w,h)) ++j;
            if (j==pages.size()) { pages.emplace_back(); assert(pages.back().place(w,h)); }
            ++count;
        }
        if(shops==0) std::cout<<"Primeira loja em "<<pages.size()<<" paginas\n";
        shops++;
    }
    assert(shops>0 && count>0);
    std::mt19937 rng(202603);
    Check f;
    for (int t=0;t<100000;t++) {
        w=1+rng()%8;h=1+rng()%8;
        if(!f.place(w,h)){ f=Check{}; assert(f.place(w,h)); }
    }
    std::cout<<shops<<" lojas, "<<count<<" ofertas e 100000 retangulos sem sobreposicao ou estouro\n";
}
"""
def main():
    items = {v["id"]:v for v in json.loads((DATA / "items.json").read_text(encoding="utf-8-sig"))["items"]}
    rows = []
    for shop in json.loads((DATA / "shops.json").read_text(encoding="utf-8-sig"))["shops"]:
        available = [q for q in shop["items"] if q["itemId"] in items]
        for q in shop["items"]:
            if q["itemId"] not in items:
                print(f'{shop["name"]} ignora item sem cadastro {q["itemId"]}')
        rows.append(str(len(available)))
        for it in available:
            d = items[it["itemId"]]
            rows.append(f'{d["width"]} {d["height"]}')
    with tempfile.TemporaryDirectory() as tmp:
        cpp = Path(tmp)/"grade.cpp"
        cpp.write_text(CPP,encoding="utf-8")
        inc = str(ROOT / "Source/AgeOfAether/Private/UI")
        exe = str(Path(tmp)/"grade.exe")
        if shutil.which("cl"):
            cmd = ["cl","/nologo","/std:c++17","/EHsc","/I"+inc,str(cpp),"/Fe:"+exe]
        else:
            cmd = ["c++","-std=c++17","-Wall","-Wextra","-Werror","-I"+inc,str(cpp),"-o",exe]
        subprocess.run(cmd,cwd=tmp,check=True)
        subprocess.run([exe],input="\n".join(rows),text=True,check=True)
if __name__=="__main__":
    main()
