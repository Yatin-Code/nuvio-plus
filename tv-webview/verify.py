"""Compare all files including index, JS, runtime config and service resources."""
import hashlib, sys, zipfile
from pathlib import Path, PurePosixPath
from xml.etree import ElementTree as ET

EXPECTED = 'd6217fd109d6636148bc50e3b4d7d1e8400030b16543c93e2a009647c2220aea'
def digest(data):
    return hashlib.sha256(data).hexdigest()

def inventory(z):
    assert not z.testzip()
    names = [i.filename for i in z.infolist() if not i.is_dir()]
    assert len(names) == len(set(names))
    for n in names:
        assert not PurePosixPath(n).is_absolute() and '..' not in PurePosixPath(n).parts and '\\' not in n
    return {n:digest(z.read(n)) for n in names}

original = Path(sys.argv[1])
assert digest(original.read_bytes()) == EXPECTED
with zipfile.ZipFile(original) as web:
    expected = inventory(web)
    assert {'index.html','config.xml','app.bundle.js','main.js','css/bundle.css','nuvio.env.js'} <= expected.keys()
    if len(sys.argv)==2:
        for n in expected:
            path = Path('res/official') / n
            path.parent.mkdir(exist_ok=True,parents=True)
            path.write_bytes(web.read(n))
        Path('shared/res').mkdir(exist_ok=True,parents=True)
        Path('shared/res/NvWebPilot.png').write_bytes(web.read('icon.png'))
        print('Prepared',len(expected),'unmodified release files')
        sys.exit()

package = Path(sys.argv[2])
with zipfile.ZipFile(package) as app:
    got = inventory(app)
    prefix = 'res/official/'
    actual = {k[len(prefix):]:v for k,v in got.items() if k.startswith(prefix)}
    assert actual == expected, ('Differences', [n for n in set(expected)|set(actual) if actual.get(n)!=expected.get(n)][:12])
    root = ET.fromstring(app.read('tizen-manifest.xml'))
    assert root.get('package')=='NvWebTV149.Pilot' and root.get('version')=='1.4.10' and root.get('api-version')=='6'
    assert root.find('{*}profile').get('name')=='tv'
    ui = root.find('{*}ui-application')
    assert ui.get('exec')=='NvWebPilot.dll' and ui.get('type')=='dotnet'
    assert ui.get('appid')==root.get('package')
    assert app.read('bin/NvWebPilot.dll')[:2]==b'MZ'
    assert got['shared/res/NvWebPilot.png']==expected['icon.png']
    assert not any(n.endswith(('.p12','.pfx','.key','.properties')) for n in got)
    print('TV manifest, entry assembly, icon and archive integrity passed')
    print('Official release SHA-256',EXPECTED)
    print('Files matching byte for byte:',len(actual))
    print('TPK bytes',package.stat().st_size,'SHA-256',digest(package.read_bytes()))
    assert not any('/' not in n and 'signature' in n for n in got)
    print('Unsigned test package for device signing')
