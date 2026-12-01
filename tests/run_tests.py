"""Host C tests. Python 3 + clang/gcc (CC environment variable), no CCS needed."""
import os
import pathlib
import subprocess
import tempfile
root = pathlib.Path(__file__).resolve().parents[1]
cc = os.environ.get('CC', 'clang' if os.name == 'nt' else 'cc')
suffix = '.exe' if os.name == 'nt' else ''
flags = ['-std=c99', '-Wall', '-Wextra', '-Werror', '-pedantic', '-I'+str(root)]
if os.environ.get('SANITIZE') == '1':
    flags += ['-fsanitize=address,undefined']
def run(args):
    subprocess.run(args, cwd=root, check=True)
with tempfile.TemporaryDirectory(prefix='lasertag-test-') as tmp:
    gun = str(pathlib.Path(tmp)/'gun.o')
    rename = ['-DWifiLink_'+s+'=GunLink_'+s for s in ['Init','Poll','Send','Connected']]
    run([cc]+flags+rename+['-c','gun_A/wifi/gun_net.c','-o',gun])
    exe = str(pathlib.Path(tmp)/('test_pair'+suffix))
    run([cc]+flags+['tests/test_pair.c','target_B/target_net.c','common/protocol.c',gun,'-o',exe])
    run([exe])
    for role in ['client','server']:
        exe = str(pathlib.Path(tmp)/('test_'+role+suffix))
        define = ['-DTARGET_WIFI_SERVER=1'] if role == 'server' else []
        run([cc]+flags+define+['tests/test_wifi_transport.c','gun_A/wifi/wifi_link.c','-o',exe])
        run([exe])
print('All host tests passed. Hardware/CCS validation remains separate.')
