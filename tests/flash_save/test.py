"""Exercise real drive scheduling, readback and API dispatch using a mock flash."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
api = (root/'src/common/api/api.c').read_text()
route = "\n".join(line for line in api.splitlines() if '{"flash-save"' in line or '{"flash-flush"' in line)
router = (api[api.index("char *api_buffer"):api.index("// \"1\" on")] +
          'static const api_cmd_t s_cmds[] = {\n' + route + '\n};\n' +
          api[api.index('const api_cmd_t *api_find('):])
with tempfile.TemporaryDirectory() as t:
    tmp = Path(t)
    (tmp/'router.inc').write_text(router)
    (tmp/'pico').mkdir()
    (tmp/'pico/stdlib.h').touch()
    (tmp/'hardware').mkdir()
    (tmp/'hardware/flash.h').write_text('#define FLASH_SECTOR_SIZE 4096\n')
    # E.JAMESON from the native Model B disc menu, Y, 2, Return, 0.
    beeb = bytes.fromhex('0014ad4a5a480253b7000003e84620000f000000000016000000000000000000000000000000000000000000000000000000000300100f1100031c0e00000a00113a07090800000000400aa3')
    # Master Elite Ra checkpoint, excluding the eight-byte in-memory name.
    master = bytes.fromhex('000c874a5a480253b7000058a64608008f8f000000002514'
                           '0000000f000000000000000009150100ffff0001000000000000710300001117'
                           '150f002d00001a000b3c00000000b03900001ab3')
    for machine, data in [('master',master), ('beeb',beeb)]:
        assert len(data) == 76
        (tmp/'cmdr').write_bytes(data.ljust(256,b'\x00'))
        builtin = next((root/'discs').glob('elite-'+('disc' if machine=='beeb' else 'master')+'-*.ssd'))
        image = tmp/'test.ssd'
        subprocess.run([sys.executable,'tools/save_disc.py',builtin,'E.JAMESON',tmp/'cmdr',image],cwd=root,check=True)
        if machine=='beeb' and len(sys.argv)>1:
            image = Path(sys.argv[1]).resolve()
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O2','-g',
                        '-fsanitize=address,undefined','-fno-sanitize-recover=all',
                        '-DMACHINE_'+machine.upper()+'=1','-I'+str(tmp),'-Isrc/common','-Isrc/common/api',
                        'tests/flash_save/test.c','src/common/api/flash_save.c','-o',tmp/'check'],cwd=root,check=True)
        output = subprocess.check_output([tmp/'check',builtin,image,'.github/release/JAMESON.cmdr'],cwd=root,text=True)
        assert 'PASS flash flush' in output
        rows = {k:json.loads(v) for k,v in (s.split(' ',1) for s in output.splitlines() if ' {' in s)}
        import zlib
        def crc(data):
            return f'{zlib.crc32(data):08x}'
        for k,v in rows.items():
            if k in ('bad','nul','large','long','no'):
                assert 'error' in v
                continue
            assert v['machine']==machine and v['source']=='flash'
            assert v['pending']==(k in ('before_frame','quiet','waiting','failed')), (k,v)
            assert v['commit_failed']==(k=='failed')
            assert v['builtin_active']==(k not in ('unsupported','other'))
            assert v['sd_save']['enabled']==(k=='other')
            assert not {'commander','credits','tally','location','data'} & v.keys()
            assert ('crc32' in v)==(v['state']=='found')
        for k in ('first','waiting','hour','slot'):
            print(k,rows[k])
        first, hour = rows['first'], rows['hour']
        saved = (root/'.github/release/JAMESON.cmdr').read_bytes()
        assert first['state']=='found' and first['commits']==1
        assert first['crc32']==crc(image.read_bytes()[256*(image.read_bytes()[271]+(image.read_bytes()[270]&3)*256):][:256])
        assert rows['waiting']==dict(first,pending=True)
        assert hour['commits']==2 and hour['crc32']==crc(saved)
        assert rows['prefix']['checked_bytes']==76 and rows['prefix']['crc32']==crc(saved[:76])
        assert hour['crc32']==rows['locked']['crc32']
        assert hour==rows['recovered']
        assert rows['failed']==dict(hour,commit_failed=True,pending=True)
        assert rows['other']==dict(hour,builtin_active=False,sd_save={'enabled':True})
        for key in ('chk','chk2','corrupt'):
            assert rows[key]['crc32']!=hour['crc32']
        for key, expected in [('unsupported','unavailable'),('empty','no_save_disc'),('quiet','no_save_disc'),
                              ('before_frame','no_save_disc'),('foreign','different_disc'),('missing','missing'),
                              ('over','short_file'),('range','invalid_catalogue'),('bounds','invalid_catalogue'),
                              ('catalogue','invalid_catalogue'),('size','invalid_catalogue'),('duplicate','duplicate')]:
            assert rows[key]['state']==expected,(key,rows[key])
        assert rows['listing']['files'][0]['name']=='E.JAMESON'
        assert len(rows['full']['files'])==31 and rows['full']['files'][0]['locked']
        assert rows['slot']['crc32']==rows['escaped']['crc32']=='cbf43926'
        assert rows['wide']['size']==65537 and rows['wide']['crc32']==crc(bytes(65537))
        assert rows['zero']['crc32']=='00000000'
        print('PASS',machine,len(rows)*100,'read-only requests including first save and hourly flush')

    # Exercise the optional desktop helper against responses from the firmware tests.
    sys.path.insert(0,str(root/'tools'))
    import check_save
    def mock(url, command=None):
        if url.endswith('/api/status'):
            return {'machine':'master','builtin':'E L I T E','disc':None,
                    'app':{'name':'elite-agent','state':'running'}}
        if command:
            op, verb, address, length = command.split()
            assert (op,verb)==('agent','peek')
            raw = b'JAMESON\r' + saved[:76]
            at = int(address,16)-0x3468
            return {'reply':'AGENT '+address+': '+raw[at:at+int(length)].hex(' ')}
        if url.endswith('?file=E.JAMESON&bytes=76'):
            return dict(rows['prefix'], machine='master')
        if url.endswith('?file=E.JAMESON'):
            return rows['hour'].copy()
        assert url.endswith('/api/flash-save?file=%24.SLOT001'),url
        return rows['slot'].copy()
    check_save.read_json=mock
    local = tmp/'scores'
    local.write_bytes(b'123456789')
    assert check_save.inspect('http://test','$.SLOT001',local)['matches_reference']
    local.write_bytes(b'123456780')
    assert not check_save.inspect('http://test','$.SLOT001',local)['matches_reference']
    assert check_save.elite_info(master)==dict(location='Ra',galaxy=1,credits=2269.4,tally=57.4)
    assert check_save.inspect('http://test',agent=True)['matched_commander']['location']=='Anisus'
    rows['prefix']['crc32']='00000000'
    mismatch=check_save.inspect('http://test',agent=True)
    assert not mismatch['matches_reference'] and 'matched_commander' not in mismatch
    print('PASS desktop checks: generic file match, mismatch, agent match and stale save')
