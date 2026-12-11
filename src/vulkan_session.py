"""Persistent WCWCAWRender binary stream transport. No Tk calls."""
import math
import time
import queue
import subprocess
import threading
import tempfile
from pathlib import Path

class VulkanSession:
    def __init__(self, executable, mesh, atlas, timeout=15, width=512, height=512, filtering='nearest'):
        if filtering not in ('nearest','linear'):
            raise ValueError('Invalid Vulkan texture filter')
        self.size = (int(width), int(height))
        if not all(1 <= n <= 4096 for n in self.size):
            raise ValueError('Invalid Vulkan framebuffer dimensions')
        self.timeout = timeout
        self.last_timing = {}
        self.events = queue.Queue(maxsize=2)
        self.closed = threading.Event()
        self.lock = threading.Lock()
        exe = Path(executable).resolve()
        self.error_log = tempfile.TemporaryFile(mode='w+b')
        try:
            self.process = subprocess.Popen(
            [str(exe), str(Path(mesh).resolve()), str(Path(atlas).resolve()),
             'unused.ppm', '--stream', str(self.size[0]), str(self.size[1]), filtering], cwd=str(exe.parent),
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.error_log,
            creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        except BaseException:
            self.error_log.close()
            raise
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.reader.start()
        try:
            kind, value = self._receive()
            if kind != 'READY':
                raise RuntimeError('Vulkan startup failed: '+str(value))
            self.gpu = value
        except BaseException as exc:
            details = self.diagnostics()
            self.close()
            raise RuntimeError(f'{exc}; {details}') from exc

    def diagnostics(self):
        code = self.process.poll()
        try:
            self.error_log.seek(0)
            detail = self.error_log.read(16384).decode('utf-8', errors='replace').strip()
        except (OSError, ValueError):
            detail = ''
        return f'Vulkan process exit code: {code}; stderr: {detail or "(empty)"}'

    def _emit(self, item):
        while not self.closed.is_set():
            try:
                self.events.put(item, timeout=.1)
                return
            except queue.Full:
                pass

    def _read(self):
        try:
            pipe = self.process.stdout
            while not self.closed.is_set():
                line = pipe.readline(4096)
                if not line or not line.endswith(b'\n'):
                    raise RuntimeError('Vulkan stream closed or invalid header')
                header = line.decode('utf-8', errors='replace').strip()
                if header.startswith('READY '):
                    self._emit(('READY', header[6:]))
                elif header.startswith('FRAME '):
                    _, w, h, n, *metrics = header.split()
                    if len(metrics) not in (0,4):raise RuntimeError('Invalid timing header')
                    timing=dict(zip(('record_ms','queue_ms','map_copy_ms','previous_pipe_write_ms'),map(float,metrics)))
                    w,h,n = int(w),int(h),int(n)
                    if (w,h)!=self.size or n!=w*h*4:
                        raise RuntimeError('Invalid Vulkan framebuffer size')
                    start=time.perf_counter()
                    pixels = pipe.read(n)
                    timing['pipe_read_ms']=(time.perf_counter()-start)*1000
                    if len(pixels)!=n:
                        raise RuntimeError('Truncated Vulkan framebuffer')
                    self._emit(('FRAME',(w,h,pixels,timing)))
                elif header.startswith(('ANIM OK ', 'ANIMPLAY OK ', 'ANIMFRAME OK')):
                    self._emit(('ANIMATION', header))
                elif header.startswith('ERROR '):
                    self._emit(('REJECTED', header[6:]))
                else:
                    raise RuntimeError(header)
        except Exception as exc:
            self._emit(('ERROR',str(exc)))

    def _receive(self):
        try:
            kind,value = self.events.get(timeout=self.timeout)
        except queue.Empty:
            raise TimeoutError('Vulkan renderer timed out')
        if kind=='ERROR':
            raise RuntimeError(value)
        return kind,value

    def render(self, matrix, picking=False):
        values = tuple(float(v) for v in matrix)
        if len(values)!=16 or not all(math.isfinite(v) for v in values):
            raise ValueError('Expected 16 finite matrix values')
        with self.lock:
            try:
                if self.closed.is_set():
                    raise RuntimeError('Vulkan session closed')
                start=time.perf_counter()
                self.process.stdin.write((' '.join(format(v,'.9g') for v in values)+(' PICK' if picking else '')+'\n').encode('ascii'))
                self.process.stdin.flush()
                kind,value = self._receive()
                if kind!='FRAME':
                    raise RuntimeError('Unexpected Vulkan response')
                w,h,pixels,timing=value
                timing['roundtrip_ms']=(time.perf_counter()-start)*1000
                self.last_timing=timing
                return w,h,pixels
            except BaseException as exc:
                details = self.diagnostics()
                self.close()
                raise RuntimeError(f'{exc}; {details}') from exc

    def _animation_command(self, command):
        if '\\n' in command or '\\r' in command:
            raise ValueError('Invalid animation command')
        with self.lock:
            if self.closed.is_set():
                raise RuntimeError('Vulkan session closed')
            self.process.stdin.write((command+'\\n').encode('utf-8'))
            self.process.stdin.flush()
            kind, value = self._receive()
            if kind == 'REJECTED':
                raise ValueError(value)
            if kind != 'ANIMATION':
                raise RuntimeError('Unexpected animation response')
            return value

    def load_animation(self, cat, groups, rig, automatic=False, static_bind=False, executable=None, normalization=None):
        def quote(path):
            value = str(path).replace('\\\\', '/')
            if '"' in value or '\\n' in value or '\\r' in value:
                raise ValueError('Invalid animation path')
            return '"' + value + '"'
        if not automatic and (static_bind or executable is not None):
            raise ValueError('Automatic rig required')
        command = ('ANIMLOADAUTO ' if automatic else 'ANIMLOAD ') + ' '.join(map(quote, (cat, groups, rig)))
        if static_bind:
            command += ' STATICBIND'
        if executable is not None:
            command += ' EXE ' + quote(executable)
        if normalization is not None:
            command += ' UNSCALED ' + str(int(normalization))
        return int(self._animation_command(command).split()[2])

    def animation_frame(self, tick):
        self._animation_command('ANIMFRAME ' + str(int(tick)))

    def animation_playback(self, operation, value=None):
        operation = operation.upper()
        if operation not in ('PLAY','PAUSE','LOOP','SPEED','STEP','SEEK','ADVANCE'):
            raise ValueError('Unknown playback operation')
        command = 'ANIMPLAY ' + operation
        if value is not None:
            command += ' ' + str(value)
        _, _, tick, playing = self._animation_command(command).split()
        return int(tick), bool(int(playing))

    def close(self):
        self.closed.set()
        p = self.process
        if p.poll() is None:
            p.kill()
        try:
            p.wait(timeout=2)
        except subprocess.TimeoutExpired:
            pass
        self.reader.join(timeout=2)
        for stream in (p.stdin,p.stdout,self.error_log):
            if stream is not None:
                stream.close()
