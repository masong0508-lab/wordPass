#include "game.h"
#include "script_career.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    // A published Indonesian selection must retain its identity after upgrade.
    assert(LANG_KO==16&&LANG_HI==17&&LANG_ID==18&&LANG_TR==19);
    assert(LANG_PICK_COUNT==21&&SCRIPT_CAREER_COUNT==10);
    char dir[]="/tmp/wp-greek-migrate-XXXXXX",cfg[128],path[128];
    assert(mkdtemp(dir));snprintf(cfg,sizeof cfg,"%s/wordPass.cfg",dir);
    scriptCareerLoad(cfg);
    scriptCareerFinish(cfg,7,180,1,3,4,2,true);
    assert(scriptDailyCareerClaim(cfg,7,20261128));
    assert(scriptDailyCareerFinish(cfg,7,20261128,181));
    // The unpublished Greek sibling used career index 7 in WPEL files.
    // Only those named files may migrate. WPID must remain Indonesian.
    ScriptCareer old={1,1,1,3,4,2,950,1};uint8_t bytes[SCRIPT_CAREER_BYTES];
    assert(scriptCareerEncode(7,&old,bytes));
    snprintf(path,sizeof path,"%s/WPEL.C0",dir);
    FILE *f=fopen(path,"wb");assert(f&&fwrite(bytes,1,sizeof bytes,f)==sizeof bytes&&!fclose(f));
    char original[128];snprintf(original,sizeof original,"%s/WPID.D1",dir);
    snprintf(path,sizeof path,"%s/WPEL.D0",dir);
    f=fopen(original,"rb");assert(f);uint8_t daily[44];
    assert(fread(daily,1,sizeof daily,f)==sizeof daily&&!fclose(f));
    f=fopen(path,"wb");assert(f&&fwrite(daily,1,sizeof daily,f)==sizeof daily&&!fclose(f));
    scriptCareerLoad(cfg);
    assert(scriptCareer[7].bestScore==180&&scriptCareer[9].bestScore==950);
    assert(scriptDailyCareer[7].bestScore==181&&scriptDailyCareer[9].bestScore==181);
    assert(scriptCareerStore(cfg,9));
    assert(!scriptCareerDecode(9,bytes,sizeof bytes,&old));
    scriptCareerLoad(cfg);assert(scriptCareer[9].bestScore==950);
    const char *names[]={"ID","EL"};
    for(unsigned i=0;i<2;i++)for(unsigned slot=0;slot<2;slot++){
        snprintf(path,sizeof path,"%s/WP%s.C%u",dir,names[i],slot);unlink(path);
        snprintf(path,sizeof path,"%s/WP%s.D%u",dir,names[i],slot);unlink(path);
    }
    assert(!rmdir(dir));
    puts("GREEK CAREER OK: legacy WPEL migration and Indonesian isolation");
}
