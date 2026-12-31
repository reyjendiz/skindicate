# Builds everything into dist/: the plugin, the window program, the picture tool, the portable zip and the installer.
# Needs: Visual Studio 2022 (C++), Python 3.12 with pillow, numpy and pyinstaller, Inno Setup 6.
import glob,hashlib,os,shutil,subprocess,sys
V='1.0.2'; R=os.path.dirname(os.path.abspath(__file__)); os.chdir(R)
O='build'; S='build/stage'; D='dist'
def run(*a,**k): print('>',' '.join(map(str,a))[:110],flush=True); subprocess.run(a,check=True,**k)
def first(*p): return next((x for q in p for x in glob.glob(os.path.expandvars(q))),None)
for d in (S,D): shutil.rmtree(d,ignore_errors=True); os.makedirs(d)
vc=first(r'C:\Program Files*\Microsoft Visual Studio\2022\*\VC\Auxiliary\Build\vcvars64.bat') or sys.exit('Visual Studio 2022 with C++ is needed')
bat=f'''@echo off
set "PATH=%SystemRoot%\\system32;%SystemRoot%;C:\\Program Files (x86)\\Microsoft Visual Studio\\Installer"
call "{vc}" >nul || exit /b 1
cd /d "{R}\\src"
set F=/nologo /utf-8 /std:c++20 /O2 /MT /EHsc /W4
cl %F% /LD my_tattoo.cpp /Fo..\\build\\ /link /OUT:..\\build\\my_tattoo.asi /IMPLIB:..\\build\\my_tattoo.lib /INCREMENTAL:NO || exit /b 1
rc /nologo /fo ..\\build\\app.res tattoo_app.rc || exit /b 1
cl %F% tattoo_app.cpp ..\\build\\app.res /Fo..\\build\\ /link /OUT:..\\build\\Skindicate.exe /INCREMENTAL:NO || exit /b 1
'''
open(O+'/build.cmd','w').write(bat); run('cmd','/c',O+'\\build.cmd')
run(sys.executable,'-m','PyInstaller','--noconfirm','--onedir','--console','--name','add','--python-option','X utf8','--icon',R+'/src/app.ico','--distpath',O+'/py','--workpath',O+'/pyw','--specpath',O,
    *sum((['--paths',f'{R}/tool/{d}'] for d in ('.','stream-texture','stream-prop')),[]),*sum((['--hidden-import',m] for m in ('stream_texture','dgtex','ttpf','zdr_slots')),[]),
    *sum((['--exclude-module',m] for m in ('scipy','matplotlib','tkinter','numba','pandas','IPython','psutil','yaml','ssl','win32api','win32con','pywintypes')),[]),R+'/tool/add.py')
K=S+'/Skindicate'; os.makedirs(S+'/plugins'); os.makedirs(K+'/_tool')
shutil.copy(O+'/my_tattoo.asi',S+'/plugins'); shutil.copy(O+'/Skindicate.exe',K); shutil.copytree(O+'/py/add',K+'/_tool/add')
for f in os.listdir('data'): shutil.copy('data/'+f,K+'/_tool')
shutil.copytree('Templates',K+'/Templates'); shutil.copytree('tattoos',K,dirs_exist_ok=True)
for f in os.listdir('text'): shutil.copy('text/'+f,K)
for f in ('LICENSE','THIRD-PARTY.md'): shutil.copy(f,K+'/_tool')
shutil.copy('installer/README-portable.txt',S+'/Skindicate - README.txt')
shutil.make_archive(f'{D}/Skindicate-{V}-portable','zip',S)
iscc=first(r'%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe',r'C:\Program Files*\Inno Setup 6\ISCC.exe') or sys.exit('Inno Setup 6 is needed')
run(iscc,'/Qp','/DVersion='+V,'installer/skindicate.iss')
with open(D+'/SHA256SUMS.txt','w',newline='\n') as o:
    for f in sorted(os.listdir(D)):
        if f!='SHA256SUMS.txt': o.write(hashlib.sha256(open(f'{D}/{f}','rb').read()).hexdigest()+'  '+f+'\n')
print(open(D+'/SHA256SUMS.txt').read())
