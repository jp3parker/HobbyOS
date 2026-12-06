#!/usr/bin/env python3
import sys
from build_support import copy_if_changed
copy_if_changed(sys.argv[1], sys.argv[2])
