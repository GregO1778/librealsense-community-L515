import importlib.util, pathlib, unittest
p=pathlib.Path(__file__).with_name('audit_publication.py');spec=importlib.util.spec_from_file_location('audit',p);audit=importlib.util.module_from_spec(spec);spec.loader.exec_module(audit)
class PublicationTests(unittest.TestCase):
 def test_private_material(self):
  for name in ['work/camera.txt','outputs/package.zip','android/release.jks','phone/adbkey','camera/depth.raw','scan/frame.ply','.env','local.properties']:
   with self.subTest(name=name):self.assertTrue(audit.issues(name,b'data'))
 def test_private_key_content(self):self.assertTrue(audit.issues('src/example.txt',b'-----BEGIN '+b'PRIVATE KEY-----'))
 def test_token_content(self):self.assertTrue(audit.issues('src/example.txt',b'gh' + b'p_' + b'a'*36))
 def test_code_and_public_assets(self):
  for name,data in [('src/camera.cpp',b'int main() {}'),('src/config.json',b'{}'),('doc/camera.png',b'\x89PNG\0data')]:self.assertEqual([],audit.issues(name,data))
 def test_encrypted_private_key(self):self.assertTrue(audit.issues('src/example.txt',b'-----BEGIN '+b'ENCRYPTED PRIVATE KEY-----'))
 def test_service_key(self):self.assertTrue(audit.issues('src/example.txt',b'sk-' + b'proj-' + b'a'*36))
 def test_version_metadata_header_collision(self):
  self.assertTrue(audit.issues('VERSION',b'2.59.2'))
  self.assertEqual([],audit.issues('COMMUNITY-VERSION.txt',b'2.59.2'))
if __name__=='__main__':unittest.main()
