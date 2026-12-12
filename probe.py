import json,subprocess as sp,pathlib as pl,sys
P=pl.Path
def call(*args):
    return sp.run(args,check=True,text=True,stdout=sp.PIPE,stderr=sp.STDOUT).stdout
def commands():
    return {r['output']:r['command'] for r in json.loads(P('build/compile_commands.json').read_bytes())}
root=P('CMakeLists.txt')
libs=P('core/libs/CMakeLists.txt')
original=libs.read_bytes()
sha=P('core/libs/nid/src/Sha1.cpp')
src=sha.read_bytes()
flag='-fzero-init-padding-bits=all'
initial=commands()
obj=next(k for k in initial if 'nid_compute_tests.dir' in k and 'Sha1.cpp' in k).replace('\\','/')
target='nid_compute_tests'
for version in ['main','fixed']:
    if version=='fixed':
        root.write_bytes(P('candidate.txt').read_bytes())
        sp.check_call(['cmake','-S','.','-B','build'])
    before=commands()
    if version=='fixed':
        assert before.keys()==initial.keys()
        for k,c in initial.items():
            assert c.replace(flag+' ','',max(0,c.count(flag)-1))==before[k],k
        print('EVIDENCE equivalent',len(before),sum(initial[k]!=before[k] for k in before))
    print(call('ninja','-C','build','-j4',target)[-400:])
    for stage in ['noop','add','remove','edit','restore']:
        if stage in ['add','remove']:
            libs.write_bytes(original+(b'\nadd_library(probe_consumer OBJECT EXCLUDE_FROM_ALL nid/src/Sha1.cpp)\n' if stage=='add' else b''))
            sp.check_call(['cmake','-S','.','-B','build'])
        if stage in ['edit','restore']:
            sha.write_bytes(src+(b'\nstatic_assert(sizeof(char) == 1);\n' if stage=='edit' else b''))
        now=commands()
        delta=sum(before[k]!=now[k] for k in initial)
        plan=call('ninja','-C','build','-n','-d','explain',target)
        print('EVIDENCE',version,stage,'delta',delta,'plan',plan[-900:])
        call('ccache','-z')
        run=call('ninja','-C','build','-j4',target)
        print('EVIDENCE',version,stage,run[-500:],call('ccache','-s')[:450])
        expected=stage in ['edit','restore'] or (stage in ['add','remove'] and version=='main')
        assert ('Sha1.cpp' in run)==expected,(stage,run)
        assert bool(delta)==(stage=='add' and version=='main')
        print(call('ctest','--test-dir','build','-R','^nid_compute$','--no-tests=error','--output-on-failure'))
