#!/usr/bin/env python3
"""Create a CVM project or open the graphical Studio workspace."""
import argparse
import json
import os
from pathlib import Path
import sys

import studio_health


def main():
    select = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    select.add_argument('--sdk', type=Path, help='trusted SDK installation prefix')
    flags, _ = select.parse_known_args()
    if flags.sdk:
        os.environ['CVM_SDK_ROOT'] = str(flags.sdk.expanduser().resolve())
    try:
        from cvmproject import VERSION, CAPABILITIES
    except (ValueError, OSError) as error:
        if os.environ.get('CVM_SDK_ROOT') or '--capabilities' in sys.argv:
            select.error(str(error))
        raise
    from studio_session import EXAMPLES, create, new_project
    if getattr(sys, 'frozen', False) and sys.argv[1:2] == ['--studio-build']:
        import studio_build
        sys.argv.pop(1)
        return studio_build.main()
    parser = argparse.ArgumentParser(description=__doc__, parents=[select], allow_abbrev=False)
    parser.add_argument('--capabilities', action='store_true', help='print selected SDK interfaces as JSON')
    parser.add_argument('--version', action='version', version='CVM ' + VERSION)
    parser.add_argument('--pico2-cpu', choices=('arm', 'riscv'), help='processor for --save-pico2 (default arm)')
    parser.add_argument('--save-pico2', type=Path, metavar='FILE', help='save the bundled monitor to a new UF2 file')
    parser.add_argument('--self-test', action='store_true', help='check bundled Tk, SDK and VM')
    parser.add_argument('project', nargs='?', type=Path, metavar='PATH',
                        help='source file, project JSON or destination directory with --new')
    parser.add_argument('--theme', type=Path, help='JSON appearance overrides')
    parser.add_argument('--new', choices=[*EXAMPLES, 'project'], help='create a project and exit')
    linux_bundle = sys.platform.startswith('linux') and getattr(sys, 'frozen', False)
    if linux_bundle:
        parser.add_argument('--install-user', action='store_true',
                            help='install or update Studio and its applications menu entry for this user')
    args = parser.parse_args()
    if args.pico2_cpu and not args.save_pico2:
        parser.error('--pico2-cpu requires --save-pico2')
    if linux_bundle and args.install_user:
        if any((args.sdk, args.project, args.theme, args.new, args.save_pico2,
                args.self_test, args.capabilities)):
            parser.error('--install-user must be used alone')
        from studio_linux import integrate, location
        try:
            integrate(Path(sys.executable).parent)
        except (OSError, ValueError) as exc:
            parser.error(str(exc))
        print(f'Installed Studio in {location()}. Open CVM Studio from your applications menu.')
        return
    if args.save_pico2:
        from cvmproject import BIN
        from studio_firmware import monitor_image
        try:
            data = monitor_image(BIN, VERSION, args.pico2_cpu or 'arm')
            with args.save_pico2.open('xb') as dest:
                dest.write(data)
        except (OSError, ValueError) as exc:
            parser.error(str(exc))
        return
    if args.capabilities:
        print(json.dumps(CAPABILITIES, sort_keys=True))
        return
    if args.new:
        if not args.project:
            parser.error('--new needs a destination directory')
        try:
            print(new_project(args.project) if args.new == 'project' else create(args.new, args.project))
        except (ValueError, TypeError, OSError, RecursionError) as error:
            parser.error(str(error))
        return
    issues = studio_health.problems(full=bool(os.environ.get('CVM_SDK_ROOT')))
    if issues:
        return studio_health.startup_error('\n'.join(issues))
    try:
        import tkinter as tk
        from studio_desktop import Desktop
        from studio_workspace import personal_theme
        from studio_settings import load_theme
    except ImportError as error:
        parser.error('Studio requires Python with Tk: ' + str(error))
    try:
        theme = load_theme(args.theme) if args.theme else personal_theme()
    except (ValueError, RecursionError, OSError) as error:
        if args.theme:
            parser.error(str(error))
        print('Ignoring personal theme:', error, file=sys.stderr)
        theme = load_theme()
    try:
        root = tk.Tk()
    except tk.TclError as error:
        parser.error('Studio needs a graphical display: ' + str(error))
    if args.self_test:
        import tempfile
        import subprocess
        from studio_help import manuals
        from studio_session import Session
        root.withdraw()
        if getattr(sys, 'frozen', False):
            from cvmproject import BIN, SDK
            from studio_firmware import MONITORS, monitor_image
            for cpu in MONITORS:
                monitor_image(BIN, VERSION, cpu)
            pages = {p.name: p for p in manuals()}
            notices = pages.get('notices.md')
            if 'LICENSE' not in pages or not pages['LICENSE'].read_text(encoding='utf-8').startswith('MIT License'):
                parser.error('Missing or invalid CVM license')
            if (not (SDK/'build.txt').is_file() or not notices
                    or f'## Studio {VERSION} ' not in notices.read_text(encoding='utf-8')):
                parser.error('Missing package identification or component inventory')
        def debug(command):
            result = subprocess.run([command[0], '--studio', *command[2:]],
                                    input=b'c\nq\n', capture_output=True, timeout=30)
            if b'\x1eready halted' not in result.stderr:
                parser.error('Packaged debugger did not finish the program')
            return result.returncode, result.stdout

        Desktop(root, theme, fixed_theme=True)
        root.update()
        try:
            with tempfile.TemporaryDirectory(prefix='Studio SDK test ') as folder:
                checks = [('desktop', 'Hello'), ('thermometer', '-5.0625 C'),
                          ('weather', 'sensor unavailable')]
                if CAPABILITIES.get('structured_basic'):
                    if not any(page.name == 'basic.md' for page in manuals()):
                        parser.error('Missing BASIC manual')
                    guide = next(p for p in manuals() if p.name == 'basic.md')
                    for image in ('studio-basic-desktop.png', 'studio-basic-blink.png'):
                        tk.PhotoImage(master=root, file=str(guide.parent/'images'/image))
                    checks.extend([('basic-input', '120 seconds'), ('basic-files', 'Check host file access'),
                                   ('basic-temperature', '23.0000 C'), ('basic-desktop', 'Sum of squares = 55'),
                                   ('basic-blink', 'LED on'), ('basic', '42')])
                for name, expected in checks:
                    session = Session(create(name, Path(folder)/name))
                    answers = b'2\n' if name == 'basic-input' else b''
                    if (session.execute('run', input_data=answers) != 'Guest exit 0' or expected not in session.console
                            or not manuals()):
                        parser.error(session.build + session.runtime + ' SDK self-test failed')
                    if name in ('thermometer', 'basic-desktop', 'basic-blink', 'basic-temperature', 'basic-input'):
                        if session.execute('debug', debug, input_data=answers) != 'Debugger exit 0' or expected not in session.console:
                            parser.error(name + ' debugger self-test failed')
        finally:
            root.destroy()
        return
    app = Desktop(root, theme, fixed_theme=bool(args.theme))
    if args.project:
        if args.project.suffix.lower() == '.json':
            app.load(args.project)
        else:
            app.open_file(args.project)
    elif app.prefs['startup'] == 'Empty document':
        app.new_file(blank=True)
    elif app.prefs['startup'] == 'Restore workspace':
        from studio_workspace import reopen
        reopen(app)
    from studio_editing import recover_drafts
    recover_drafts(app)
    root.mainloop()


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, ImportError) as error:
        sys.exit(studio_health.startup_error(str(error)))
