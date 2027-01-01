import io
import tarfile
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from pages_artifact import check_origin, unpack


class ArtifactTest(unittest.TestCase):
    def test_only_a_successful_main_verification_of_this_revision(self):
        revision = 'a' * 40
        run = dict(path='.github/workflows/pages.yml', event='workflow_dispatch',
                   head_branch='main', conclusion='success', status='completed',
                   display_title=f'Browser Pages for {revision} (publish requested = false)')
        check_origin(run, revision)
        for key, value in dict(path='other.yml', event='push', head_branch='branch',
                               conclusion='failure', status='in_progress',
                               display_title=run['display_title'].replace('false', 'true')).items():
            with self.subTest(key=key), self.assertRaises(ValueError):
                check_origin({**run, key: value}, revision)
        with self.assertRaises(ValueError):
            check_origin(run, 'b' * 40)

    def test_regular_files_only(self):
        for name, kind in [('./classic/index.html', tarfile.REGTYPE), ('../outside', tarfile.REGTYPE),
                           ('./link', tarfile.SYMTYPE), ('./device', tarfile.CHRTYPE)]:
            with self.subTest(name=name), TemporaryDirectory() as directory:
                root = Path(directory) / 'site'
                data = io.BytesIO()
                with tarfile.open(fileobj=data, mode='w') as archive:
                    item = tarfile.TarInfo(name)
                    item.type = kind
                    archive.addfile(item)
                data.seek(0)
                if name == './classic/index.html':
                    unpack(data, root)
                    self.assertTrue((root / name).is_file())
                else:
                    with self.assertRaises(ValueError):
                        unpack(data, root)


if __name__ == '__main__':
    unittest.main()
