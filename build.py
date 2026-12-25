from pathlib import Path
import xml.etree.ElementTree as ET
import os,subprocess,sys,concurrent.futures
root=Path(__file__).resolve().parent
binpath=Path(os.environ['ARMCC_BIN'])
for part in (sys.argv[1:] or ['Boot','App']):
 user=root/part/'USER'; project=next(user.glob('GD32*.uvprojx')); target=ET.parse(project); c=target.find('.//Cads/VariousControls'); inc=['-I'+x for x in c.findtext('IncludePath').split(';')];defs=['-D'+x for x in c.findtext('Define').split(',')]; obj=user/'Objects';obj.mkdir(exist_ok=True);cpu=['--cpu','Cortex-M4.fp.sp']; files=[x.findtext('FilePath') for x in target.findall('.//Groups/Group/Files/File') if x.findtext('FileType') in ('1','2')];objects=['Objects/'+Path(x).stem+'.o' for x in files]
 def run(cmd):
  proc=subprocess.run([str(binpath/(cmd[0]+'.exe'))]+cmd[1:],cwd=user,stdout=subprocess.PIPE,stderr=subprocess.STDOUT);return proc.returncode,proc.stdout.decode('gbk',errors='replace')
 def compile(item):
  src,out=item;opts=['armasm']+cpu+['--apcs=interwork'] if src.endswith('.s') else ['armcc']+cpu+['--thumb','--c99','-O2','-Ospace','--split_sections','--no-multibyte-chars']+defs+inc+['-c'];return run(opts+[src,'-o',out])
 with concurrent.futures.ThreadPoolExecutor(4) as workers:results=list(workers.map(compile,zip(files,objects)))
 (obj/'compile.log').write_text('\n'.join(log for code,log in results),encoding='utf-8');
 for code,log in results:
  if log:print(log[:1400])
 if any(code for code,log in results):sys.exit(1)
 stem='Objects/'+project.stem;lnp=obj/'firmware.lnp';lnp.write_text('\n'.join([' '.join(cpu)]+objects+['--strict','--scatter ota_layout.sct','--map','--symbols','--info sizes','--info totals','--info summarysizes','--info unused','--list Objects/firmware.map','-o '+stem+'.axf']),encoding='ascii')
 for cmd in [['armlink','--via','Objects/firmware.lnp'],['fromelf','--bin','-o',stem+'.bin',stem+'.axf'],['fromelf','--i32combined','-o',stem+'.hex',stem+'.axf']]:
  code,log=run(cmd);print(log[:1300]);
  if code:sys.exit(code)
 print(part,(user/(stem+'.bin')).stat().st_size,'bytes')
