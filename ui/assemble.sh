#!/bin/sh
set -eu
cd "$(dirname "$0")"
{
 echo "(()=>{'use strict';"
 for part in dots liquid bridge widgets compare views player app; do
   sed 's/^export //' "$part.js"
   echo ';'
 done
 echo '})();'
} > "$1"
