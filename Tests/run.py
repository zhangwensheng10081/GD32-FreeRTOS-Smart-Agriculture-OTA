from pathlib import Path
import os,sys,shutil,tempfile,subprocess
root=Path(__file__).resolve().parent.parent
cc=os.getenv('HOST_GCC') or shutil.which('gcc') or 'gcc'
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
with tempfile.TemporaryDirectory() as out:
 for test,source,includes in [('download',['App/HW/scr/ota_download.c','App/HMAC/scr/utils_md5.c'],['App/HW/inc','App/HMAC/inc']),('journal',['Shared/ota_storage.c'],[]),('boot',['Boot/HW/scr/boot.c'],['Boot/HW/inc'])]:
    exe=Path(out)/(test+'.exe')
    args=[cc,'-std=c99','-O2','-ITests/'+test,'-IShared']+['-I'+x for x in includes]+[str(next((root/'Tests'/test).glob('*.c')))]+source+['-o',str(exe)]
    subprocess.run(args,cwd=root,env=env,check=True)
    subprocess.run([str(exe)],env=env,check=True,timeout=25)
