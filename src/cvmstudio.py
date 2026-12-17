#!/usr/bin/env python3
"""Create a CVM project or open the graphical Studio workspace."""
import argparse
from pathlib import Path
import sys

from cvmproject import user_directory
from studio_session import EXAMPLES, create, new_project


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project', nargs='?', type=Path)
    parser.add_argument('--theme', type=Path, help='JSON appearance overrides')
    parser.add_argument('--new', choices=[*EXAMPLES, 'project'], help='create a project and exit')
    args = parser.parse_args()
    if args.new:
        if not args.project:
            parser.error('--new needs a destination directory')
        try:
            print(new_project(args.project) if args.new == 'project' else create(args.new, args.project))
        except (ValueError, TypeError, OSError, RecursionError) as error:
            parser.error(str(error))
        return
    try:
        import tkinter as tk
        from studio_desktop import Desktop
        from studio_settings import load_theme
    except ImportError as error:
        parser.error('Studio requires Python with Tk: ' + str(error))
    personal = user_directory()/'theme.json'
    try:
        theme = load_theme(args.theme or (personal if personal.is_file() else None))
    except (ValueError, RecursionError, OSError) as error:
        if args.theme:
            parser.error(str(error))
        print('Ignoring personal theme:', error, file=sys.stderr)
        theme = load_theme()
    try:
        root = tk.Tk()
    except tk.TclError as error:
        parser.error('Studio needs a graphical display: ' + str(error))
    app = Desktop(root, theme, fixed_theme=bool(args.theme))
    if args.project:
        app.load(args.project)
    root.mainloop()


if __name__ == '__main__':
    main()
