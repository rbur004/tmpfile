#!/bin/bash
. version
github_user=rbur004

mkdir gitdoc
cd gitdoc
git init
git remote add origin git@github.com:${github_user}/${PROJECT}.git
git fetch origin
#next line fails in this script, but works when run manually?
git checkout --orphan gh-pages
git pull  origin gh-pages
