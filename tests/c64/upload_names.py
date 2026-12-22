from pathlib import Path
import tempfile, subprocess
s=Path("src/boards/presto/presto_net.c").read_text()
with tempfile.TemporaryDirectory() as td:
    for machine,names in [('C64','PORTTEST.P00 a.d64 b.D81 c.crt d.t64'),('SPECTRUM','x.tap x.tzx x.sna x.z80'),('BEEB','x.ssd x.dsd'),('MASTER','x.ssd x.dsd')]:
        c='#include <stdbool.h>\n#include <string.h>\n#include <strings.h>\n#include <ctype.h>\n#include <assert.h>\n'
        c+=s[s.index('static bool is_disc_name'):s.index('static bool parse_url')]
        c+='int main(int n,char **v){char out[64];while(--n){name_from(v[n],strlen(v[n]),out,64);assert(!strcmp(out,v[n])&&is_disc_name(out));} name_from("test",4,out,64);'
        c+='assert(!strcmp(out,"test.ssd"));}' if machine in ['MASTER','BEEB'] else 'assert(!is_disc_name(out));}'
        subprocess.run(['clang','-x','c','-','-o',td+'/names','-DMACHINE_'+machine+'=1'],input=c.encode(),check=True)
        subprocess.run([td+'/names',*names.split()],check=True)
        print(machine,'names OK')
