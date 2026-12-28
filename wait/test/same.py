import sys; sys.path.insert(0, 'D:/Default Project/projects/assassins-creed/ac4blunderbuss/cpmod')
import forgelib as F
r = lambda f: [(e.id, e.name, e.read()) for e in F.forge_entries(f)]
print('rebuild from main now = tested build:', r('D:/AC4-WAIT/test/first_build.forge') == r('D:/AC4-WAIT/ui/out/DataPC_EditorMenuUI.forge'))
