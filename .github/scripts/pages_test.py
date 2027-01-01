import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from pages import check_release, check_site, check_revision


class PagesTest(unittest.TestCase):
    revision = 'a' * 40
    tag = '0.1.0-test.76'

    def test_full_commit_only(self):
        check_revision(self.revision, '', 'false')
        check_revision('6c55bd660826c877b7fac167b97ee9ff7e856f9c', '', 'true')
        check_revision(self.revision, self.tag, 'true')
        with self.assertRaises(ValueError):
            check_revision(self.revision, '', 'true')
        for value in ['main', 'HEAD~1', self.tag, 'a' * 39, 'a' * 40 + '\n']:
            with self.subTest(value=value), self.assertRaises(ValueError):
                check_revision(value, self.tag, 'false')

    def test_published_release(self):
        data = {
            f'git/ref/tags/{self.tag}': {'object': {'type': 'commit', 'sha': self.revision}},
            f'releases/tags/{self.tag}': {
                'tag_name': self.tag, 'draft': False, 'prerelease': True, 'published_at': '2026-12-31',
                'target_commitish': self.revision,
                'body': f'Version {self.tag}, commit {self.revision}\n<!-- run 123 -->\n',
            },
            'actions/runs/123': {
                'path': '.github/workflows/release.yml', 'event': 'workflow_dispatch',
                'head_branch': 'main', 'head_sha': self.revision, 'display_title': f'Test release {self.tag}',
                'status': 'completed', 'conclusion': 'success',
            },
        }
        check_release(self.tag, self.revision, data.__getitem__)
        for tag in ['main', '0.1.0-test.0', '0.1.0-test.01', self.tag + '/..']:
            with self.assertRaises(ValueError):
                check_release(tag, self.revision, data.__getitem__)
        for record in data.values():
            for key, value in record.items():
                record[key] = {'type': 'commit', 'sha': 'b' * 40} if key == 'object' else None
                with self.subTest(key=key), self.assertRaises(ValueError):
                    check_release(self.tag, self.revision, data.__getitem__)
                record[key] = value

    def test_static_grid_package(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ('index.html styles.css ui.js projects.js engine.js engine.wasm worklet.js renderer.js').split():
                (root / name).write_text(name)
            grid = root / 'grid'
            grid.mkdir()
            for name in ('index.html main.js canvas.js fonts.js input.js instantiate.mjs meter.js scheduling.js '
                         'grid.wasm LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt').split():
                (grid / name).write_text(name)
            with self.assertRaises(ValueError):
                check_site(root)
            with self.assertRaises(ValueError):
                check_site(root, grid=True)
            (root / 'index.html').write_text('<a href="./grid/">Note Grid preview</a>')
            script = grid / 'main.js'
            script.write_text("fetch('./grid.wasm')")
            digest = check_site(root, grid=True)
            script.write_text("fetch('/font.ttc')")
            with self.assertRaises(ValueError):
                check_site(root, grid=True)
            script.write_text("fetch('./grid.wasm')")
            wasm = grid / 'grid.wasm'
            wasm.write_text('changed')
            self.assertNotEqual(check_site(root, grid=True), digest)
            extra = grid / 'server.py'
            extra.touch()
            with self.assertRaises(ValueError):
                check_site(root, grid=True)
            extra.unlink()
            wasm.unlink()
            with self.assertRaises(ValueError):
                check_site(root, grid=True)
            wasm.symlink_to('canvas.js')
            with self.assertRaises(ValueError):
                check_site(root, grid=True)

    def test_production_files_only(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ['engine.js', 'engine.wasm', 'projects.js', 'renderer.js', 'styles.css', 'ui.js', 'worklet.js']:
                (root / name).write_text(name)
            index = root / 'index.html'
            index.write_text('<script src="./ui.js"></script>')
            digest = check_site(root)
            index.write_text('<script src="/ui.js"></script>')
            with self.assertRaises(ValueError):
                check_site(root)
            index.write_text('changed')
            self.assertNotEqual(digest, check_site(root))
            extra = root / '.env'
            extra.touch()
            with self.assertRaises(ValueError):
                check_site(root)
            extra.unlink()
            index.unlink()
            with self.assertRaises(ValueError):
                check_site(root)
            index.symlink_to('ui.js')
            with self.assertRaises(ValueError):
                check_site(root)


if __name__ == '__main__':
    unittest.main()
