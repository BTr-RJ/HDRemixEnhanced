import json
from pathlib import Path
import unittest
from check_runtime_kit import check_launcher


class LauncherTest(unittest.TestCase):
    def test_linux(self):
        m = json.loads((Path(__file__).resolve().parents[2]/'recomplauncher.json').read_bytes())
        m['prepare']['done'].append('{data}/runtime/0.63.0.ready')
        for action in ('start','prepare'):
            m[action]['program'] = ['AppRun']
        files = {'AppRun','usr/bin/HDRemixEnhanced','usr/bin/ssf2t-setup','build-local-linux.sh','build-linux-core.sh','recomplauncher.json'}
        def check():
            def read(name):
                if name not in files:
                    raise FileNotFoundError(name)
                return json.dumps(m).encode()
            check_launcher(read, files, '0.63.0', False)
        check()
        for name in list(files):
            files.remove(name)
            with self.assertRaises((ValueError,FileNotFoundError)):
                check()
            files.add(name)
        m['start']['program'] = ['HDRemixEnhanced.exe']
        with self.assertRaises(ValueError):
            check()
        m['start']['program'] = ['AppRun']
        m['prepare']['args'].pop()
        with self.assertRaises(ValueError):
            check()


if __name__ == '__main__':
    unittest.main()
