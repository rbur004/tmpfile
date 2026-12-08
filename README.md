# Tmpfile

ca. 2012 learning exercise for writing a C extension for Ruby. 
Created a better temporary file gem than the then Ruby tempfile gem. 

The newer version of tempfile has improved a lot, so this gem hasn't been needed for sometime. It is still a good reference and test gem for me.

* Docs :: https://rbur004.github.io/tmpfile/
* Source :: https://github.com/rbur004/wikk_configuration
* Gem :: https://rubygems.org/gems/tmpfile

## Installation

Install the gem and add to the application's Gemfile by executing:

```bash
bundle add tmpfile
```

If bundler is not being used to manage dependencies, install the gem by executing:

```bash
gem install tmpfile
```

## Usage
See test/test_tmpfile.rb
```
require 'tmpfile'

# Create a named temporary file, that gets deleted at the end of the block
TmpFileMod::TmpFile.open('/tmp/xxx','w+') do |fd|
  # Puts adds a '\n' to first 2 arguments, but not the 3rd, as it already ends in \n
  fd.puts "Hello World #{Time.now}", 10, "no extra new line\n"
  
  # print doesn't add a '\n'
  fd.print 'Another '
  fd.print "Line\n"

  # Back to the start of the file
  fd.rewind
  # Read in line at a time  
  fd.each_line do |l|  
    puts l
  end
end

# For debugging, the delete on close can be disabled.
TmpFileMod::TmpFile.open('/tmp/xxx','w+') do |fd|
  fd.no_unlink; #For testing, so we can see what was produced.
	...
end
```

## Development

After checking out the repo, run `bin/setup` to install dependencies. Then, run `rake test` to run the tests. You can also run `bin/console` for an interactive prompt that will allow you to experiment.

To install this gem onto your local machine, run `bundle exec rake install`. To release a new version, update the version number in `version.rb`, and then run `bundle exec rake release`, which will create a git tag for the version, push git commits and the created tag, and push the `.gem` file to [rubygems.org](https://rubygems.org).

### build test cycle becomes 
I'm using 'rv run' to isolate my ruby versions for testing.
If you don't use rv, then drop the 'rv run' prefix 
```
rv run bundle exec rake compile
rv run rake test
```

### Building gem and installing gem locally:
```
rv run gem build tmpfile.gemspec
rv run bundle exec rake install
```
### Released with
```
git tag -a 1.0.2 -m "Tmpfile release '1.0.2'"; git push
rv run bundle exec rake release
```

## License

The gem is available as open source under the terms of the [MIT License](https://opensource.org/licenses/MIT).
