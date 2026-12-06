#!/usr/bin/env python3
"""Finite straight-line mutable storage provenance; no external solver dependency."""
from pathlib import Path
import argparse,hashlib,json,os,subprocess
from mutable_storage_witnesses import (
    check_contradiction, check_escaped_root, check_producer, check_slot_result,
    run_slot_witnesses, run_unescaped_control,
)
ROOT=Path(__file__).resolve().parents[2]
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--compiler',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
 a=p.parse_args();compiler=a.compiler.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
 fixture=ROOT/'tests/fixtures/physical_semantics/mutable_storage';matrix=json.loads((fixture/'matrix.json').read_text());rows=[];commands=[]
 env={**os.environ,'FISICS_MAX_PROCS':'0','PYTHONDONTWRITEBYTECODE':'1'};env.pop('FISICS_OVERLAY',None)
 def run(name,args,code):
  cmd=list(map(str,args));q=subprocess.run(cmd,cwd=ROOT,env=env,capture_output=True,text=True,timeout=60)
  (out/(name+'.log')).write_text(q.stdout+q.stderr);commands.append(dict(id=name,argv=cmd,exit=q.returncode,expected=code))
  assert q.returncode==code,(name,q.returncode,(q.stdout+q.stderr)[-1800:])
 for x in [*matrix['cases'],*json.loads((fixture/'guards.json').read_text())['cases']]:
  source=fixture/x['file'];assert hashlib.sha256(source.read_bytes()).hexdigest()==x['sha256']
  report=out/(x['id']+'.json');diag=out/(x['id']+'-diagnostics.json')
  args=[compiler,'-I'+str(ROOT/'include'),'--overlay=physics-semantics','--physical-semantics-policy',fixture/'policy.json','--physical-semantics-strict','--physical-semantics-function','check']
  declared_flag = '--physical-semantics-allow-declared-boundaries'
  literal_flag = '--physical-semantics-allow-literal-assumptions'
  if x['id'] == 'trusted-producer':
   for label, flags in [('neither', []), ('literal', [literal_flag]), ('declared', [declared_flag])]:
    name = 'trusted-producer-' + label
    destination = out / (name + '.json')
    declared = declared_flag in flags
    run(name, [*args, *flags, '--emit-physical-semantics-json', destination, source], 0 if declared else 1)
    check_producer(source, json.loads(destination.read_text()), declared=declared, literal=literal_flag in flags)
  elif x['classification']=='trust':
   run(x['id']+'-permission-denied',[*args,'--emit-physical-semantics-json',report,source],1)
  code=0 if x['classification'] in ['positive','trust'] else 1
  run(x['id'],[*args,declared_flag,literal_flag,'--emit-physical-semantics-json',report,source],code)
  d=json.loads(report.read_text());sel=d['selection'];assert sel['accepted']==(code==0)
  assert sel['required']==sel['checked']+sel['permitted_trust']+sel['blocked']
  assert code or (sel['checked']>0 and sel['blocked']==0)
  if x['classification']=='positive':assert sel['permitted_trust']==0
  if x['classification']=='trust':assert sel['permitted_trust']>0
  if x['classification']=='negative':
   run(x['id']+'-diagnostics',[compiler,'-I'+str(ROOT/'include'),'--overlay=physics-semantics','--physical-semantics-policy',fixture/'policy.json','--dump-sema','--emit-diags-json',diag,source],1)
   diagnostics = json.loads(diag.read_text())
   assert any(z['code_id'] in [4316,4317,4318] for z in diagnostics['diagnostics'])
   if x['id'] == 'wrong-read':
    check_contradiction(source, d, diagnostics, 's[1];}', 'return')
   elif x['id'] == 'wrong-overwrite':
    check_contradiction(source, d, diagnostics, 's[0]=b', '=')
  if x['id'] == 'write-read':
   check_slot_result(source, d)
  elif x['id'] == 'late-address':
   check_escaped_root(source, d)
   run_unescaped_control(run, [*args, declared_flag, literal_flag], source, out)
  elif x['id'] == 'trusted-producer':
   check_producer(source, d, declared=True, literal=True)
  rows.append(dict(id=x['id'],classification=x['classification'],selection=sel))
 row_source=ROOT/'tests/final/cases/15__row_origin.c'
 for route,first in [(2,'first'),(5,'other'),(8,'struct Owner')]:
  flags=[f'-DROUTE={route}','-DPHYSICAL=1',f'-DUSE_B={int(route!=5)}']
  label=f'row-origin-{route}'
  run(label,[compiler,'--overlay=physics-semantics','--physical-semantics-policy',fixture/'policy.json',*flags,'-c',row_source,'-o',out/(label+'.o')],1)
  marker='struct Owner {' if route==8 else 'double '+first+'[2]'
  line=next(i for i,text in enumerate(row_source.read_text().splitlines(),1) if marker in text)
  diagnostic=(out/(label+'.log')).read_text().splitlines()[0]
  assert 'physical argument mismatch' in diagnostic and diagnostic.endswith(f'{row_source}:{line}'),diagnostic
 run_slot_witnesses(run, compiler, ROOT/'include', fixture, out)
 # A portable runtime storage example must preserve normal C and ABI behavior.
 src=out/'ordinary.c';src.write_text('double pick(double x,double y){double m[2][2];m[0][0]=x;m[1][1]=y;m[0][0]+=y;return m[0][0];} int main(void){return pick(3,4)!=7;}\n')
 for mode,flags in [('off',[]),('units',['--overlay=physics-units']),('physical',['--overlay=physics-semantics','--physical-semantics-policy',fixture/'policy.json'])]:
  exe=out/('ordinary-'+mode);run(mode+'-compile',[compiler,*flags,src,'-o',exe],0);run(mode+'-run',[exe],0)
 exe=out/'ordinary-clang';run('clang-compile',['clang','-std=c99','-Wall','-Wextra','-Werror','-pedantic',src,'-o',exe],0);run('clang-run',[exe],0)
 result=dict(passed=True,cases=rows,commands=commands,compiler_sha256=hashlib.sha256(compiler.read_bytes()).hexdigest(),matrix_sha256=hashlib.sha256((fixture/'matrix.json').read_bytes()).hexdigest())
 (out/'results.json').write_text(json.dumps(result,indent=2)+'\n');print('Mutable storage PASS',len(rows),'cases')
if __name__=='__main__':main()
