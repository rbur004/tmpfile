#!/bin/bash
# Creates doc/* from embedded 'yard' comments in c and ruby code
rm -rf ./docs/*
rv run bundle exec yard doc
cp -R ./docs/* ./gitdoc/
