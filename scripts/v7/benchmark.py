#!/usr/bin/env python3
"""Build and measure Base, artifact DARM and v7 on the release inputs."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from collections import defaultdict
import csv
import fcntl
import hashlib
import json
import math
import os
import re
import shlex
import statistics as stat
import subprocess
import time

REPO = Path(__file__).resolve().parents[2]
ROLES = ('Base', 'DARM', 'v7')
CORE = {
    'pcm': ('pcm.hip.cpp', [], ['-DCHECK']),
    'nqu': ('nqueen.hip.cpp', [], ['-I./common/inc/', '-L./common/lib/', '-lcutil_x86_64']),
    'bit': ('bitonic_sort.cpp', [], []),
    'dct': ('dctq.cpp', [], []),
    'ms': ('mergesort.cpp', [], []),
    'lud': ('lud_kernel.hip.cpp', ['-s','2048'], []),
    'srad': ('srad.hip.cpp', ['2048','2048','0','127','0','127','0.5','2'], []),
    'gpu_ex': ('gpu_example.cpp', [], ['-fno-unroll-loops']),
}
ENV = dict(os.environ, HIP_VISIBLE_DEVICES='0', ROCR_VISIBLE_DEVICES='0')
ASSEMBLY_FIELDS = ('NumVgprs', 'NumSgprs', 'NumAgprs', 'ScratchSize', 'Occupancy',
                   'VGPR Spill', 'SGPR Spill', 'Insts', 'stores')


def save(path, value):
    tmp = path.with_suffix('.tmp')
    tmp.write_text(json.dumps(value, indent=2, sort_keys=True)+'\n')
    tmp.replace(path)


def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def run(argv, log, cwd=None, env=None, check=True, timeout=900):
    argv = list(map(str, argv))
    log.parent.mkdir(parents=True, exist_ok=True)
    log.with_suffix(log.suffix+'.argv').write_text(shlex.join(argv)+'\n')
    start = time.monotonic()
    with log.open('wb') as f:
        res = subprocess.run(argv, cwd=cwd, env=ENV | (env or {}),
                             stdout=f, stderr=subprocess.STDOUT, timeout=timeout)
    elapsed = time.monotonic()-start
    if check and res.returncode:
        raise RuntimeError(f'exit {res.returncode}, {log}')
    return res.returncode, elapsed


def slot(cfg, role):
    return OUT/'build'/cfg/role


def native(cfg):
    name, sep, rest = cfg.partition('_bs')
    if not sep:
        return
    bs = int(rest.split('_')[0])
    dirname = 'customization/gpu_example' if name == 'gpu_ex' else 'benchmarks/'+name.upper()
    source, args, extra = CORE[name]
    return name, bs, EVAL/'benchmarks'/dirname, source, args, extra


def host_link(cfg, out):
    name, bs, srcdir, source, args, extra = native(cfg)
    common = [ROCM/'bin/hipcc','-O2' if name=='lud' else '-O3','--offload-arch=gfx906']
    flags = [f'-DBLOCK_SIZE={bs}']
    if name == 'lud':
        source_text = (srcdir/source).read_text()
        source_text = re.sub(r'/\*(hipLaunchKernelGGL\(lud_diagonal.*?;)[ ]*\*/',r'\1',source_text)
        source_text = source_text.replace('// hipLaunchKernelGGL(lud_diagonal','hipLaunchKernelGGL(lud_diagonal')
        if bs <= 32:
            source_text = re.sub(r'/\*((?:dim3 dimGrid|hipLaunchKernelGGL\(lud_internal).*?;)[ ]*\*/',
                                 r'\1',source_text)
        source = out/'lud_kernel.hip.cpp'
        source.write_text(source_text)
        run(['gcc','-O2','-Icommon','-c','common/common.c','-o',out/'common.o'],
            out/'host-common.log', srcdir)
        run([*common,*flags,'-Icommon','-c','lud.hip.cpp','-o',out/'host.o'],
            out/'host-lud.log', srcdir)
        extra = ['-I.','-c']
    exe = out/('kern.o' if name == 'lud' else 'bench')
    driver = out/'driver.log'
    run([*common,'-###',*flags,*extra,source,'-o',exe], driver, srcdir)
    commands = [shlex.split(line) for line in driver.read_text().splitlines()
                if line.lstrip().startswith('"')]
    device = next(i for i,c in enumerate(commands) if '-cc1' in c and
                  c[c.index('-triple')+1].startswith('amdgcn'))
    placeholder = commands[device][commands[device].index('-o')+1]
    for i, c in enumerate(commands[device+1:]):
        run([out/'device.o' if a==placeholder else a for a in c],out/f'host-link-{i}.log',srcdir)
    if name == 'lud':
        source_text = (srcdir/source).read_text()
        source_text = re.sub(r'/\*(hipLaunchKernelGGL\(lud_diagonal.*?;)[ ]*\*/',r'\1',source_text)
        source_text = source_text.replace('// hipLaunchKernelGGL(lud_diagonal','hipLaunchKernelGGL(lud_diagonal')
        if bs <= 32:
            source_text = re.sub(r'/\*((?:dim3 dimGrid|hipLaunchKernelGGL\(lud_internal).*?;)[ ]*\*/',
                                 r'\1',source_text)
        source = out/'lud_kernel.hip.cpp'
        source.write_text(source_text)
        run([*common,out/'common.o',out/'kern.o',out/'host.o','-o',out/'bench','-lm'],
            out/'host-link-final.log',srcdir)


def isa_resources(path):
    assembly = path.read_text()
    instructions, _, metadata = assembly.partition('.amdgpu_metadata')
    rows = {}
    symbols = re.findall(r'(?m)^\s*\.type\s+([^,\s]+),@function\s*$',
                         instructions)
    for fn in symbols:
        entry = re.search(r'(?m)^'+re.escape(fn)+r':[^\n]*\n',instructions)
        if not entry:
            continue
        end = instructions.index('\n.Lfunc_end',entry.end())
        body = instructions[entry.end():end]
        end_metrics = re.search(r'(?m)^\s*\.size\s+[^\n]*',instructions[end:])
        comments = instructions[end:end + (end_metrics.end() if end_metrics else 0)]
        kernel_pos = instructions.find(f'; Kernel info:',end)
        next_fn = re.search(r'(?m)^\s*\.type\s+[^,\s]+,@function\s*$',instructions[end:])
        if kernel_pos >= 0 and next_fn and kernel_pos<end+next_fn.start():
            comments = instructions[kernel_pos:end+next_fn.start()]
        elif kernel_pos >= 0 and not next_fn:
            comments = instructions[kernel_pos:]
        metrics = {key:int(value) for key,value in
                   re.findall(r'(?m)^\s*;\s*([^:\n]+):\s*(\d+)\s*$',comments)
                   if key in ASSEMBLY_FIELDS}
        metrics['Insts'] = len(re.findall(r'(?m)^\t(?:[sv]_|(?:global|flat|buffer|image|ds|scratch)_)\w+\b',body))
        metrics['stores'] = len(re.findall(r'(?m)^\t(?:global|flat|buffer)_store\w*\b',body))
        rows[fn] = metrics
    for record in re.split(r'(?m)^  - ',metadata):
        match = re.search(r'(?m)^    \.name:\s*(\S+)',record)
        if not match or match[1] not in rows:
            continue
        for key, field in [('VGPR Spill','vgpr_spill_count'),('SGPR Spill','sgpr_spill_count'),
                           ('NumAgprs','agpr_count'),('NumVgprs','vgpr_count'),('NumSgprs','sgpr_count')]:
            match_value = re.search(r'\.'+field+r':\s*(\d+)',record)
            if match_value:
                rows[match[1]][key] = int(match_value[1])
    return rows


def prepare(cfg):
    out = OUT/'build'/cfg
    out.mkdir(parents=True, exist_ok=True)
    source = INPUTS[cfg]
    target = out/'common.ll'
    provenance = out/'common.json'
    if not provenance.exists():
        native_ms_flags = ['-gvn','-mem2reg','-simplifycfg'] if cfg.startswith('ms_') else []
        run([BOOTSTRAP, *native_ms_flags,'-sroa','-early-cse','-newgvn','-instcombine',
             '-verify','-S',source,'-o',target],out/'common.log')
        save(provenance,dict(source=str(source),source_sha256=sha(source),common_sha256=sha(target)))
    return target


def build(cfg, role, common):
    out = slot(cfg,role)
    out.mkdir(parents=True,exist_ok=True)
    record = out/'build.json'
    if record.exists() and json.loads(record.read_text())['ok']:
        return True
    stage = 'cfmelder'
    elapsed = 0.0
    try:
        ir = common if role=='Base' else out/'input.ll'
        if role != 'Base':
            binary, flags = {
                'DARM': (DARM,['-cf-merging-similarity-threshold=0.2']),
                'v7': (FINAL,['-darm-pre-canonicalize=false']),
            }[role]
            _,elapsed = run([binary,'-cfmelder',*flags,'-verify','-S',common,'-o',ir],out/'meld.log')
            if role=='DARM' and DARM_TRACE:
                observed = defaultdict(lambda: defaultdict(int))
                for fn,kind in re.findall(r'^RELEASE_MERGE fn=(\S+) kind=(\S+)',
                                          (out/'meld.log').read_text(),re.M):
                    observed[fn][kind] += 1
                save(out/'counts.json',observed)
        stage = 'amdgpu backend'
        run([REPO/'scripts/rocm_compile_asm.sh',ir,out/'isa.s','--o3-out',out/'o3.ll',
             '--obj-out',out/'device.o','--hsaco-out',out/'kernel.hsaco'],out/'backend.log',
            env={'ROCM_PATH':str(ROCM)})
        stage = 'static cost and resources'
        run([BOOTSTRAP,'-cfmelder','-darm-report-static-cost','-verify','-disable-output',ir],
            out/'cost.log')
        metrics = isa_resources(out/'isa.s')
        if native(cfg):
            stage = 'host link'
            host_link(cfg,out)
        save(record,dict(ok=True,cfmelder_seconds=elapsed,ir_sha256=sha(ir),resources=metrics))
        ok = True
    except Exception as err:
        save(record,dict(ok=False,stage=stage,error=str(err),cfmelder_seconds=elapsed))
        ok = False
    print('BUILD', cfg, role, 'OK' if ok else 'FAILED', flush=True)
    return ok


def build_all(configs, roles, jobs):
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        builds = []
        canonical = {pool.submit(prepare,c):c for c in sorted(configs,key=lambda k:-INPUTS[k].stat().st_size)}
        for f in as_completed(canonical):
            cfg = canonical[f]
            try:
                common = f.result()
            except Exception as err:
                print('PREPARE FAILED',cfg,str(err),flush=True)
                for role in roles:
                    out=slot(cfg,role); out.mkdir(parents=True,exist_ok=True)
                    save(out/'build.json',dict(ok=False,stage='preprocessing',error=str(err)))
                continue
            builds.extend(pool.submit(build,cfg,role,common) for role in roles)
        for f in as_completed(builds):
            f.result()


def clocks(path):
    run([ROCM/'bin/rocm-smi','--showclocks','--showtemp','--showperflevel'],
        path,check=False,timeout=30)


def timed(argv, log, **kwargs):
    clocks(log.with_suffix('.before.smi'))
    try:
        return run(argv,log,check=False,**kwargs)
    finally:
        clocks(log.with_suffix('.after.smi'))


def rotate(roles, round_index):
    if round_index < 0:
        return roles
    shift = round_index % len(roles)
    order = roles[shift:]+roles[:shift]
    return order if round_index//len(roles)%2==0 else order[::-1]


def kernels(cfg, role):
    d = slot(cfg,role)
    isa = d/'isa.s'
    if not isa.exists():
        return []
    return re.findall(r'(?m)^\s*\.amdgpu_hsa_kernel\s+([^\s,]+)',isa.read_text()) or re.findall(
        r'(?m)^\s*\.amdhsa_kernel\s+([^\s,]+)',isa.read_text())


def hsaco(cfg, role):
    return slot(cfg,role)/'kernel.hsaco'


def available(cfg):
    roles = []
    for role in ROLES:
        path = slot(cfg,role)/'build.json'
        if path.exists() and json.loads(path.read_text())['ok']:
            roles.append(role)
    return roles


def dump_match(got, ref, floating):
    if sha(got)==sha(ref):
        return True
    if not floating:
        return False
    import array
    a,b = array.array('f'),array.array('f')
    a.frombytes(got.read_bytes())
    b.frombytes(ref.read_bytes())
    return len(a)==len(b) and all(x==y or (abs(x-y)<=1e-4 and abs(x-y)/max(abs(y),1e-12)<=1e-4)
                                  for x,y in zip(a,b))


def native_sample(cfg, role, sample, out):
    name, bs, srcdir, _source, args, _extra = native(cfg)
    args = ['-g','15',str(bs*2)] if name=='nqu' else args
    path = out/f'{sample+1:03}-{role}'
    path.mkdir(exist_ok=True)
    already = path/'sample.json'
    if already.exists():
        return json.loads(already.read_text())
    log = path/'benchmark.log'
    events = path/'samples.tsv'
    events.unlink(missing_ok=True)
    preload = [RUNNERS/'libhip-samples.so']
    if name not in ('nqu','pcm','bit','ms'):
        preload.append(EVAL/'out/verify/libverify_d2h.so')
    env = dict(LD_PRELOAD=':'.join(map(str,preload)), DARM_HIP_EVENT_LOG=str(events),
               DARM_VERIFY_PREFIX=str(path/'dump'))
    code,_ = timed([slot(cfg,role)/'bench',*args],log,cwd=srcdir,env=env)
    output = log.read_text(errors='replace')
    outputs = sorted(path.glob('dump.d2h_*.bin'))
    status = 'PASS'
    error = ''
    if code:
        status,error = 'RUN_FAILED', f'exit {code}'
    elif name=='nqu':
        match = re.search(r'GPU:\s*15 queen = (\d+)',output)
        if not match or match[1]!='2279184':
            status,error = 'VALIDATION_FAILED', match[1] if match else 'missing queen count'
    elif name=='pcm':
        if len(re.findall(r'(?m)^CHECK PASS [0-9]+$',output))!=32768 or 'CHECK FAIL' in output:
            status,error = 'VALIDATION_FAILED', 'native sort checks did not pass for every block'
    elif name in ('bit','ms'):
        if 'FAIL' in output or 'execution time' not in output:
            status,error = 'VALIDATION_FAILED', 'native sort check failed or no timing'
    else:
        refdir = out/'000-Base'
        refs = sorted(refdir.glob('dump.d2h_*.bin'))
        if not outputs or len(refs)!=len(outputs):
            status,error = 'VALIDATION_FAILED', f'expected {len(refs)} output buffers, got {len(outputs)}'
        elif not all(dump_match(got, ref, name in ('lud','srad'))
                     for got,ref in zip(outputs,refs)):
            status,error = 'VALIDATION_FAILED', 'device output differs from Base'
        elif re.search(r'(?im)\b(?:verification failed|incorrect|check fail(?:ed)?|not sorted|dismatch|mismatch)\b',output):
            status,error = 'VALIDATION_FAILED', 'benchmark reported an incorrect result'
    totals = defaultdict(float)
    if events.exists():
        for line in events.read_text().splitlines():
            fn, us = line.rsplit('\t',1)
            totals[fn] += float(us)
    expected = {fn for fn in kernels(cfg,role)
                if not (cfg=='lud_bs64' and 'lud_internal' in fn)}
    if status=='PASS' and (not totals or not expected.issubset(totals)):
        status,error = 'MEASUREMENT_FAILED', f'missing GPU timing for an expected kernel: {list(totals)}'
    result = dict(status=status,error=error,times_us=dict(totals), log=str(log),
                  outputs={p.name:sha(p) for p in outputs})
    save(already,result)
    if path.name!='000-Base' and status=='PASS':
        for p in outputs:
            p.unlink()
    return result


def measure_native(cfg, roles, out):
    warmup = -1 if cfg!='nqu_bs256_original' else 0
    count = 50 if cfg!='nqu_bs256_original' else 1
    result = []
    bad = set()
    for j in range(warmup,count):
        if j == 20:
            samples = defaultdict(list)
            for row in result:
                if row['round']>=0 and row['status']=='PASS':
                    for fn,value in row['times_us'].items():
                        samples[fn,row['role']].append(value)
            if samples and all(len(s)>=20 and stat.median(s)>=100 for s in samples.values()):
                break
        for role in rotate(roles,j):
            if role in bad:
                continue
            row = native_sample(cfg,role,j,out)
            result.append(dict(row,role=role,round=j))
            if row['status']=='RUN_FAILED' or (j < 0 and row['status']!='PASS'):
                bad.add(role)
    return result


def replay_rows(path, fallback_role, fn, code):
    table = path/'samples.csv'
    if not table.exists():
        return [dict(role=fallback_role,status='RUN_FAILED',error=f'exit {code}, missing {table}',
                     times_us={}, log=str(path.with_suffix('.log')))]
    rows = []
    with table.open() as f:
        for record in csv.DictReader(f):
            if record['warmup']!='0':
                continue
            ok = record['full_output_passed']=='1'
            rows.append(dict(role=record.get('mode',fallback_role),
                             status='PASS' if ok else 'VALIDATION_FAILED',
                             error='' if ok else 'benchmark oracle mismatch',
                             times_us={fn:float(record['microseconds'])},
                             log=str(path.with_suffix('.log'))))
    return rows


def measure_replay(cfg, roles, out, fixture):
    result = []
    for j in range(5):
        for role in rotate(roles,j):
            sub = out/f'{j:02}-{role}'
            if not (sub/'samples.csv').exists():
                code,_ = timed([RUNNERS/'replay','--kernel',hsaco(cfg,role),'--input',fixture,
                                '--mode','benchmark','--warmup',1,'--repeat',10,'--output',sub],
                               sub.with_suffix('.log'))
            else:
                code = 0
            fn = next(line.split()[1] for line in fixture.read_text().splitlines()
                      if line.startswith('kernel '))
            result.extend(replay_rows(sub, role, fn, code))
    return result


def measure_tpacf(cfg, roles, out):
    result = []
    manifest = out/'variants.txt'
    manifest.write_text(''.join(f'{r} {hsaco(cfg,r)}\n' for r in roles))
    for fn,sym in [('ACFKernel',False),('ACFKernelSymm',True)]:
        sub = out/fn
        fixture = FIXTURES['ACFKernelSymm' if sym else 'ACFKernel']
        log = sub.with_suffix('.log')
        code = 0
        if not (sub/'samples.csv').exists():
            code,_ = timed([RUNNERS/'tpacf','--kernel',manifest,'--input',fixture,
                            '--mode','benchmark','--warmup',2,'--repeat',50,'--output',sub],
                           log,env={'ROUND5_TPACF_SYMM':'1'} if sym else None)
        suffix = next((x for x in kernels(cfg,roles[0]) if fn in x and ('Symm' in x)==sym),fn)
        result.extend(replay_rows(sub,None,suffix,code))
    return result


def measure_oss(cfg, roles, out):
    if 'Base' not in roles:
        raise RuntimeError('missing Base oracle')
    log = out/'oss.log'
    n = 262144 if cfg=='opencv_hsv_lab' else 65536
    if not log.exists():
        timed([RUNNERS/'oss-runner',cfg,n,1,50,*[f'{r}:{hsaco(cfg,r)}' for r in roles]],log)
    body = log.read_text(errors='replace')
    fn = kernels(cfg,'Base')[0]
    result = []
    for role,ms,err in re.findall(r'^RELEASE_SAMPLE (\S+) (\S+) (\S+)',body,re.M):
        ok = float(err)<=1e-5
        result.append(dict(role=role,status='PASS' if ok else 'VALIDATION_FAILED',
                           error='' if ok else f'max relative error {err}',
                           times_us={fn:1000*float(ms)},log=str(log)))
    if not result:
        raise RuntimeError(f'no benchmark samples, {log}')
    return result


def measure_batched_native(cfg, roles, out, runner):
    fn = kernels(cfg,roles[0])[0]
    data = out/'interleaved.csv'
    log = out/(runner+'.log')
    bs = int(cfg.split('_bs')[1])
    code = 0
    if not data.exists():
        variants = [f'{r}={hsaco(cfg,r)}' for r in roles]
        device_args = [fn] if runner == 'dct' else []
        code,_ = timed([RUNNERS/runner,bs,20,data,*device_args,*variants],
                       log,timeout=1200)
    rows = []
    if data.exists():
        with data.open() as f:
            for row in csv.DictReader(f):
                if runner == 'dct':
                    passed = row['mismatched_values'] == '0'
                else:
                    passed = row['checked_blocks'] == '32768'
                rows.append(dict(role=row['mode'],round=int(row['round']),
                                 status='PASS' if passed else 'VALIDATION_FAILED',
                                 times_us={fn:float(row['microseconds'])},log=str(log),
                                 error='' if passed else 'benchmark oracle mismatch'))
    if code:
        rows.append(dict(role=None,status='RUN_FAILED',times_us={},log=str(log),error=f'exit {code}'))
    return rows


def measure(configs):
    for cfg in configs:
        missing = [role for role in ROLES if not (slot(cfg, role)/'build.json').exists()]
        if missing:
            raise RuntimeError(f'{cfg}: no build record for {", ".join(missing)}')
        dest = OUT/'gpu'/cfg
        dest.mkdir(parents=True,exist_ok=True)
        file = dest/'runs.json'
        if file.exists():
            continue
        roles = available(cfg)
        try:
            if not roles:
                raise RuntimeError('no successful build')
            runner = cfg.split('_bs')[0]
            if (runner in ('pcm','dct') and 'Base' in roles and
                    (RUNNERS/runner).is_file() and not list(dest.glob('*/sample.json'))):
                rows = measure_batched_native(cfg,roles,dest,runner)
            elif native(cfg):
                rows = measure_native(cfg,roles,dest)
            elif cfg=='OOD_TPACF':
                rows = measure_tpacf(cfg,roles,dest)
            elif cfg.startswith('OOD_') or cfg=='vllm_fp4':
                rows = measure_replay(cfg,roles,dest,FIXTURES[cfg])
            else:
                rows = measure_oss(cfg,roles,dest)
            save(file,rows)
            print('TIMED',cfg,len(rows),{r['status'] for r in rows},flush=True)
        except Exception as err:
            print('GPU FAILED',cfg,repr(err),flush=True)
            save(dest/'error.json',dict(error=str(err)))


def summarize(configs):
    rows = []
    failures = []
    for cfg in configs:
        dest = OUT/'gpu'/cfg
        table = dest/'runs.json'
        if not table.exists():
            failures.append(dict(configuration=cfg,error='no GPU runs',log=str(dest/'error.json')))
        results = json.loads(table.read_text()) if table.exists() else []
        times = defaultdict(list)
        builds = {}
        costs = {}
        merge_counts = {}
        all_kernels = set()
        for role in ROLES:
            slot_dir = slot(cfg,role)
            path = slot_dir/'build.json'
            build = json.loads(path.read_text()) if path.exists() else {}
            builds[role] = build
            all_kernels.update(kernels(cfg,role))
            if not build.get('ok'):
                failures.append(dict(configuration=cfg,role=role,**build))
                continue
            costs[role] = {fn:float(x) for fn,x in re.findall(r'^DARM_STATIC_COST fn=(\S+) cost=(\S+)',
                                 (slot_dir/'cost.log').read_text(),re.M)}
            info = slot_dir/'counts.json'
            merge_counts[role] = json.loads(info.read_text()) if info.exists() else {}
        for r in results:
            if r['status']!='PASS':
                failures.append(dict(configuration=cfg,**r))
            elif r.get('round',0)>=0:
                for fn,time_us in r['times_us'].items():
                    times[fn,r['role']].append(time_us)
                    if not all_kernels:
                        all_kernels.add(fn)
        for fn in sorted(all_kernels):
            if cfg=='lud_bs64' and 'lud_internal' in fn:
                failures.append(dict(configuration=cfg,kernel=fn,
                    error='64 × 64 threads exceeds gfx906 limit of 1024 threads per block'))
            group = 'OOD' if cfg.startswith('OOD_') else 'supplemental' if cfg in (
                'vllm_fp4','gpu_ex_bs32','nqu_bs256_original') else 'core' if native(cfg) else 'open-source'
            row = dict(configuration=cfg,kernel=fn,group=group)
            for role in ROLES:
                values = times[fn,role]
                row[role+'_n'] = len(values)
                if values:
                    median = stat.median(values)
                    row[role+'_median_us'] = median
                    low,_,high = stat.quantiles(values,n=4,method='inclusive') if len(values)>1 else (median,)*3
                    row[role+'_IQR_us'] = high-low
                    minimum = 50 if median < 100 else 20
                    if len(values)<minimum:
                        failures.append(dict(configuration=cfg,kernel=fn,role=role,
                                             error=f'{len(values)} valid samples; need {minimum}'))
                isa = slot(cfg,role)/'isa.s'
                resources = isa_resources(isa) if isa.exists() else {}
                for field in ASSEMBLY_FIELDS:
                    row[role+'_'+field] = resources.get(fn,{}).get(field)
                row[role+'_static_cost'] = costs.get(role,{}).get(fn)
                row[role+'_cfmelder_seconds_config'] = builds[role].get('cfmelder_seconds')
                for kind in ('B2B','B2R','R2R'):
                    evidence = merge_counts.get(role,{}).get(fn,{})
                    row[role+'_'+kind] = (0 if role=='Base' or
                        (slot(cfg,role)/'counts.json').exists() else None) if kind not in evidence else evidence[kind]
            for ref,version in [('Base','DARM'),('Base','v7'),('DARM','v7')]:
                a,b = (row.get(r+'_median_us') for r in (ref,version))
                if a and b:
                    row[version+'_speedup_'+ref] = a/b
            rows.append(row)
    fields = list(dict.fromkeys(k for row in rows for k in row))
    with (OUT/'benchmark.csv').open('w') as f:
        writer = csv.DictWriter(f,fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    summary = {}
    for group in ('core','open-source','OOD','supplemental'):
        paired = [r for r in rows if r['group']==group and all(
            r.get(role+'_n',0)>=(50 if r.get(role+'_median_us',math.inf)<100 else 20)
            for role in ROLES)]
        summary[group] = dict(total=sum(r['group']==group for r in rows),paired=len(paired))
        for role in ('DARM','v7'):
            if paired:
                summary[group][role] = stat.geometric_mean(r[role+'_speedup_Base'] for r in paired)
    save(OUT/'geomeans.json',summary)
    save(OUT/'benchmark-failures.json',failures)
    print(summary,flush=True)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('phase',choices=('build','gpu','summarize'))
    parser.add_argument('--roles',nargs='+',choices=ROLES,default=ROLES)
    parser.add_argument('--jobs',type=int,default=6)
    parser.add_argument('--config',action='append')
    parser.add_argument('--inputs',type=Path,required=True,
                        help='JSON mapping the configuration names to original IR paths')
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--eval',type=Path,required=True,help='Native benchmark source directory')
    parser.add_argument('--runners',type=Path,help='Directory containing the replay, TPACF, OSS and HIP event tools')
    parser.add_argument('--fixtures',type=Path,help='JSON mapping replay names to benchmark oracle files')
    parser.add_argument('--gpu-lock',type=Path,help='Shared lock file for the gfx906 device')
    parser.add_argument('--rocm',type=Path,default=Path('/opt/rocm'))
    parser.add_argument('--common-opt',type=Path,help='LLVM 12 opt for preprocessing and static cost')
    parser.add_argument('--v7',type=Path,help='The release opt binary')
    parser.add_argument('--darm',type=Path,help='The separately built artifact opt binary')
    parser.add_argument('--darm-trace',action='store_true',
                        help='Read committed merge types from artifact RELEASE_MERGE records')
    args = parser.parse_args()
    global OUT, EVAL, ROCM, BOOTSTRAP, FINAL, DARM, INPUTS, RUNNERS, FIXTURES, DARM_TRACE
    OUT, EVAL, ROCM = args.out.resolve(), args.eval.resolve(), args.rocm.resolve()
    BOOTSTRAP, FINAL, DARM = args.common_opt, args.v7, args.darm
    DARM_TRACE = args.darm_trace
    RUNNERS = args.runners
    FIXTURES = {k:Path(p) for k,p in json.loads(args.fixtures.read_text()).items()} if args.fixtures else {}
    INPUTS = {k:Path(p) for k,p in json.loads(args.inputs.read_text()).items()}
    configs = args.config or list(INPUTS)
    unknown = set(configs)-INPUTS.keys()
    if unknown:
        parser.error(f'unknown configurations: {sorted(unknown)}')
    if args.phase=='build' and (not BOOTSTRAP or ('DARM' in args.roles and not DARM) or
                               ('v7' in args.roles and not FINAL)):
        parser.error('build requires --common-opt and the opt binary for each selected melding version')
    if args.phase=='gpu' and not (args.gpu_lock and RUNNERS and args.fixtures):
        parser.error('gpu requires --gpu-lock, --runners and --fixtures')
    OUT.mkdir(parents=True,exist_ok=True)
    if args.phase=='build':
        build_all(configs,args.roles,args.jobs)
    elif args.phase=='gpu':
        with args.gpu_lock.open('a') as lock:
            fcntl.flock(lock,fcntl.LOCK_EX)
            measure(configs)
    else:
        summarize(configs)


if __name__ == '__main__':
    main()
