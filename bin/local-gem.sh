#!/bin/bash
#Need to run from command line.
. version

rv run gem build tmpfile.gemspec
rv run bundle exec rake install

#Install the gem locally, so we can test all is well, before releasing the gem.
rv run gem install pkg/${PROJECT}-${VERSION}.gem
